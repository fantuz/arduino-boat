#include <assert.h>
#include <stdio.h>
#include "../../examples/WindBridge05/MegaMotion.h"

using namespace Boat05;

static void testKnob() {
  Encoder e;
  e.begin(true, true);
  // Duplicate levels, bounce and half-step reversal do not count.
  e.edge(true, true);
  e.edge(true, false);
  e.edge(true, true);
  assert(e.take() == 0);
  e.edge(true, false);
  e.edge(false, false);
  assert(e.take() == 1 && e.take() == 0);
  e.edge(false, true);
  e.edge(true, true);
  assert(e.take() == 1);
  e.edge(false, true);
  e.edge(false, false);
  e.edge(true, false);
  e.edge(true, true);
  assert(e.take() == -2);
  e.edge(false, false);  // Impossible simultaneous transition
  assert(e.take() == 0);
  for (int j = 0; j < 200; ++j) {
    e.edge(false, true);
    e.edge(true, true);
    e.edge(true, false);
    e.edge(false, false);
  }
  assert(e.take() == 127);
  for (int j = 0; j < 200; ++j) {
    e.edge(true, false);
    e.edge(true, true);
    e.edge(false, true);
    e.edge(false, false);
  }
  assert(e.take() == -127);
  e.begin(false, true); // Boot between detents
  e.edge(true, true);
  assert(!e.take());
}

static void testKey() {
  Button button;
  assert(!button.press(0, true) && !button.press(200, true));
  assert(!button.press(250, false) && !button.press(281, false));
  assert(!button.press(300, true) && !button.press(310, false));
  assert(!button.press(320, true) && !button.press(349, true));
  assert(button.press(350, true) && !button.press(390, true));
  assert(!button.press(420, false) && !button.press(455, false));
  assert(!button.press(0xfffffff0u, true) && !button.press(13, true));
  assert(button.press(14, true));
}

static bool closeTo(float v, float target) { return fabsf(v - target) < 0.1f; }

static void testAttitude() {
  MotionAxes level{0, 0, 16384}, gyro{800, -800, 0}, north{-3000, 0, 0};
  Attitude s = estimate(20, level, gyro, north);
  assert(s.valid && s.magnetic && s.stampMs == 20);
  assert(!s.roll && !s.pitch && !s.heading);
  assert(closeTo(s.gyroX, 7) && closeTo(s.gyroY, -7));
  s = estimate(21, level, gyro, {0, -2500, 0});
  assert(closeTo(s.heading, 270));
  s = estimate(22, level, gyro, {3300, 0, 0});
  assert(closeTo(s.heading, 180));
  // Heading 45 degrees on a rolled board, including a vertical field component.
  s = estimate(23, {0, 11585, 11585}, gyro, {-2000, 0, -2828});
  assert(s.valid && s.magnetic && closeTo(s.heading, 45) && closeTo(s.roll, 45));
  s = estimate(24, {11585, 0, 11585}, gyro, {1414, 2000, -1414});
  assert(s.valid && s.magnetic && closeTo(s.heading, 90) && closeTo(s.pitch, 45));
  assert(!estimate(25, {0, 0, 400}, gyro, north).valid);
  assert(!estimate(26, {0, 0, 30800}, gyro, north).valid);
  assert(!estimate(27, {16384, 0, 0}, gyro, north).valid);
  s = estimate(28, level, gyro, {0, 0, -2700});
  assert(s.valid && !s.magnetic); // Indeterminate horizontal component
  assert(!estimate(29, level, gyro, {0, 1, 3}).magnetic);
  assert(!estimate(30, level, gyro, {12000, 0, 0}).magnetic);
}

// Exercise the real bus state machine with the Arduino Wire register API.
struct FakeWire {
  uint8_t address = 0, reg = 0, count = 0, position = 0;
  uint8_t data[6] = {};
  int reads = 0, writes = 0;
  bool ready = true, absent = false, wrongId = false, partial = false;
  bool timeout = false, stalled = false, nack = false;
  void begin() {}
  void setWireTimeout(uint32_t us, bool reset) { assert(us == 1500 && reset); }
  void clearWireTimeoutFlag() { timeout = false; }
  bool getWireTimeoutFlag() const { return timeout; }
  void beginTransmission(uint8_t id) {
    assert(id == BW_IMU_AG || id == BW_IMU_M);
    address = id;
    count = position = 0;
  }
  void write(uint8_t v) {
    if (!count) reg = v;
    else data[0] = v;
    ++count;
  }
  uint8_t endTransmission(bool stop = true) {
    assert(stop == (count == 2));
    if (stop) {
      ++writes;
      if (address == BW_IMU_AG && reg == 0x22) assert(data[0] == 0x44);
      if (address == BW_IMU_M && reg == 0x22) assert(data[0] == 0);
    }
    return (absent || (stop && nack)) ? 2 : 0;
  }
  uint8_t requestFrom(uint8_t id, uint8_t n) {
    ++reads;
    assert(id == address && count == 1);
    timeout = stalled;
    if (reg == 0x0f) {
      assert(n == 1);
      data[0] = id == BW_IMU_AG ? 0x68 : (wrongId ? 0 : 0x3d);
    } else if (reg == 0x17 || reg == 0x27) {
      assert(n == 1 && (reg == 0x17) == (id == BW_IMU_AG));
      data[0] = ready ? (reg == 0x17 ? 3 : 8) : 0;
    } else {
      assert(n == 6);
      for (auto &b : data) b = 0;
      if (id == BW_IMU_M) {
        assert(reg == 0xa8);
        data[1] = 0xf4; // -3072 X
      } else if (reg == 0x28) data[5] = 0x40; // +1 g on Z
      else {
        assert(reg == 0x18);
        data[2] = 0xe0;
        data[3] = 0xfc; // -800 Y
      }
    }
    return partial ? uint8_t(n-1) : n;
  }
  int read() { assert(position < 6); return data[position++]; }
};

static void testBus() {
  FakeWire bus;
  MotionBus<FakeWire> m(bus);
  auto run = [&](uint32_t start, unsigned length) {
    for (unsigned i = 0; i < length; ++i) {
      const int before = bus.reads + bus.writes;
      m.tick(start + i);
      assert(bus.reads + bus.writes <= before + 1);
    }
  };
  m.begin();
  assert(!m.online() && !m.value().valid && !m.faults());
  const uint32_t t = 0xffffff90u;
  run(t, 116);
  assert(m.online() && !m.value().valid && bus.writes == 8);
  run(t + 116, 103);
  assert(m.value().valid && m.value().magnetic && closeTo(m.value().heading, 0));
  assert(closeTo(m.value().gyroY, -7) && m.value().stampMs == t + 209);
  bus.stalled = true;
  m.tick(t + 309);
  assert(!m.online() && !m.value().valid && m.faults() == 1);
  const int reads = bus.reads;
  run(t + 310, 1999);
  assert(bus.reads == reads);
  bus.stalled = false;
  bus.wrongId = true;
  run(t + 2309, 2);
  assert(!m.online() && m.faults() == 2 && bus.writes == 8);
  bus.wrongId = false;
  bus.absent = true;
  m.tick(t + 4310);
  assert(!m.online() && m.faults() == 3 && bus.writes == 8);
  bus.absent = false;
  bus.nack = true;
  run(t + 6310, 3);
  assert(!m.online() && m.faults() == 4);
  bus.nack = false;
  run(t + 8312, 220);
  assert(m.online() && m.value().valid);
  bus.ready = false;
  run(t + 8532, 500);
  assert(!m.online() && !m.value().valid && m.faults() == 5);
  bus.ready = true;
  bus.partial = true;
  m.tick(t + 11021);
  assert(!m.online() && m.faults() == 6);
  bus.partial = false;
  run(t + 13021, 220);
  assert(m.online() && m.value().valid);
  m.tick(t + 13330);
  m.tick(t + 13410);
  assert(!m.online() && !m.value().valid && m.faults() == 7);
}

int main() {
  testKnob();
  testKey();
  testAttitude();
  testBus();
  puts("Encoder, button, attitude, LSM9DS1 timeout and recovery passed");
}
