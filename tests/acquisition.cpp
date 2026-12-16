// c++ -std=c++11 -Isrc tests/acquisition.cpp src/BoatAcquisition.cpp -o /tmp/boat-acquisition
#include "BoatAcquisition.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <deque>
#include <vector>

namespace {
using namespace BoatWind;
using Frame = std::vector<uint8_t>;

// Fixed RTU vectors independent of the production encoder.
const Frame read2 = {2, 3, 0, 0, 0, 1, 0x84, 0x39};
const Frame read3 = {3, 3, 0, 0, 0, 1, 0x85, 0xe8};
const Frame vane = {2, 3, 2, 2, 0x8f, 0xbc, 0x80};
const Frame cups = {3, 3, 2, 0, 0x25, 0, 0x5f};

// Advance simulated time only when the test explicitly calls step().
struct Bench : SensorPort {
  Acquisition sensor;
  uint32_t now;
  std::deque<uint8_t> rx;
  std::vector<Frame> sent;
  int adc = -1, conversions = 0, releases = 0, reads = 0;
  bool busy = false, refuse = false, stuck = false, noise = false;

  explicit Bench(SensorConfig cfg = SensorConfig(), uint32_t start = 0) : now(start) {
    assert(sensor.begin(cfg, now));
    step(0);
    assert(sent.empty() && !sensor.sample().valid);
  }
  int readByte() override {
    assert(++reads <= 16);  // A noisy line may never become empty.
    if (noise) return 0xff;
    if (rx.empty()) return -1;
    const int b = rx.front();
    rx.pop_front();
    return b;
  }
  bool startTx(const uint8_t *data, uint8_t len) override {
    assert(!busy);
    if (refuse) return false;
    const Frame frame(data, data + len);
    assert(frame == read2 || frame == read3);
    sent.push_back(frame);
    busy = true;
    return true;
  }
  bool txDone() override { assert(busy); return !stuck; }
  void releaseTx() override { assert(busy); busy = false; ++releases; }
  void startAdc() override { ++conversions; }
  int adcResult() override { return adc; }
  void step(uint32_t elapsed) {
    now += elapsed;
    reads = 0;
    sensor.tick(*this, now);
  }
  void transmit() {
    step(5);
    assert(busy);
    step(9);  // Eight bytes at 9600 baud.
    assert(!busy);
  }
  void inject(const Frame &frame, uint32_t elapsed = 10) {
    rx.insert(rx.end(), frame.begin(), frame.end());
    step(elapsed);
  }
  void reply(const Frame &frame, uint32_t elapsed = 10) {
    inject(frame, elapsed);
    step(5);  // End-of-frame gap.
  }
};

void digitalPair() {
  const uint32_t start = UINT32_MAX - 28;
  Bench b(SensorConfig(), start);
  b.transmit();
  Frame echo = read2;
  echo.insert(echo.end(), vane.begin(), vane.end());
  b.reply(echo);
  assert(!b.sensor.sample().valid);  // No half pairs.
  b.transmit();
  b.inject(Frame(cups.begin(), cups.begin() + 3));
  b.reply(Frame(cups.begin() + 3, cups.end()), 3);
  const WindSample &s = b.sensor.sample();
  const SensorStats &stats = b.sensor.stats();
  assert((b.sent == std::vector<Frame>{read2, read3}) && b.releases == 2);
  assert(s.valid && s.stampMs == start && s.degrees == 65.5f);
  assert(std::fabs(s.mps - 3.7f) < 0.001f && stats.good == 1);
  assert(stats.maxCycleMs == b.now - start && stats.maxSkewMs == 32);

  b.step(start + 500 - b.now);  // Next cycle. Missing cups after a valid vane.
  b.transmit();
  b.reply({2, 3, 2, 14, 16, 0xf9, 0xe8});
  b.transmit();
  b.step(250);
  assert(!s.valid && stats.timeouts == 1 && stats.good == 1);
  b.inject(cups);  // This late reply must never become the next sample.
  assert(!s.valid && b.sent.size() == 4);
  b.step(start + 2000 - b.now);  // Skip two slots without a catch-up burst.
  assert(stats.missed == 2 && stats.cycles == 3);
  b.step(1);
  assert(b.rx.empty() && b.sent.size() == 4);
  b.transmit();
  b.reply(vane);
  b.transmit();
  b.reply(cups);
  assert(s.valid && s.stampMs == start + 2000 && stats.good == 2);
}

void badReplies() {
  for (const Frame &bad : {cups, Frame{2, 3, 2}, Frame{2, 0x83, 2, 0x30, 0xf1},
                           Frame{2, 4, 2, 0, 1, 0x3c, 0xf0}, Frame(8, 0xff)}) {
    Bench b;
    b.transmit();
    b.reply(bad);
    b.step(100);
    assert(!b.sensor.sample().valid && b.sensor.stats().badFrames == 1);
    assert(b.sent.size() == 1);  // No retry or speed request.
  }
  Bench corrupt;
  corrupt.transmit();
  Frame damaged = vane;
  damaged.back() ^= 1;
  corrupt.reply(damaged);
  assert(corrupt.sensor.stats().crcErrors == 1 && !corrupt.sensor.sample().valid);

  Bench absent;
  absent.transmit();
  absent.inject(read2);  // Local echo alone never succeeds.
  absent.step(240);
  assert(absent.sensor.stats().timeouts == 1 && absent.sent.size() == 1);

  Bench high;
  high.transmit();
  high.reply(vane);
  high.transmit();
  high.reply({3, 3, 2, 1, 0x45, 1, 0xe7});  // 32.5 m/s.
  assert(high.sensor.stats().outOfRange == 1 && !high.sensor.sample().valid);
}

void portFaults() {
  Acquisition disabled;
  SensorConfig invalid;
  invalid.revision = static_cast<Vane>(42);
  assert(!disabled.begin(invalid, 0));
  invalid = SensorConfig();
  invalid.periodMs = 0;
  assert(!disabled.begin(invalid, 0));
  for (bool noise : {false, true}) {
    Bench b;
    b.noise = noise;
    b.refuse = !noise;
    for (int i = 0; i < 250; ++i) b.step(1);
    assert(b.sensor.stats().portErrors == 1 && b.sent.empty());
    assert(!b.sensor.sample().valid);
  }
  Bench stuck;
  stuck.stuck = true;
  stuck.step(5);
  stuck.step(49);
  assert(stuck.busy);
  stuck.step(1);
  assert(!stuck.busy && stuck.releases == 1 && stuck.sensor.stats().portErrors == 1);

  SensorConfig cfg;
  cfg.maxSkewMs = 40;
  for (uint32_t lag : {21U, 22U}) {
    Bench b(cfg);
    b.transmit();
    b.reply(vane);
    b.transmit();
    b.reply(cups, lag);
    assert(b.sensor.stats().maxSkewMs == 19 + lag);
    assert(b.sensor.sample().valid == (lag == 21));
    assert(b.sensor.stats().skewErrors == (lag == 21 ? 0U : 1U));
  }
}

void analogPair() {
  SensorConfig cfg;
  cfg.analogCups = true;
  cfg.revision = Vane::V1;
  for (int raw : {-1, 0, 341, 682, 683}) {
    Bench b(cfg);
    b.transmit();
    b.reply({2, 3, 2, 0, 4, 0xfd, 0x87});  // Sector 4.
    assert(b.conversions == 1 && !b.sensor.sample().valid);
    b.step(1);
    b.adc = raw;
    b.step(9);
    const WindSample &s = b.sensor.sample();
    assert(b.sent.size() == 1 && s.valid == (raw >= 0 && raw <= 682));
    if (raw < 0) assert(b.sensor.stats().portErrors == 1);
    else if (raw > 682) assert(b.sensor.stats().outOfRange == 1);
    else assert(s.degrees == 90 && std::fabs(s.mps - raw / 341 * 15.0f) < 0.001f);
  }
  Bench sector(cfg);
  sector.transmit();
  sector.reply({2, 3, 2, 0, 16, 0xfd, 0x88});
  assert(sector.sensor.stats().outOfRange == 1 && sector.conversions == 0);
}
}  // namespace

int main() {
  digitalPair();
  badReplies();
  portFaults();
  analogPair();
  std::puts("Nonblocking acquisition tests passed");
}
