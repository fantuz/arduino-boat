#include "../../examples/WindBridge04/Gateway.h"
#include <assert.h>
#include <limits>

struct FakeCan {
  bool present = true, busy = false, unacked = false, claiming = false;
  int opens = 0, polls = 0, attempts = 0, cancels = 0;
  uint8_t sid = 0;
  float speed = 0, angle = 0;

  bool open() { ++opens; return present; }
  bool ready() const { return !claiming; }
  void poll() { ++polls; }
  bool send(uint8_t id, float mps, float degrees) {
    ++attempts;
    sid = id;
    speed = mps;
    angle = degrees;
    return !busy;
  }
  bool cancel() { ++cancels; return unacked; }
};

struct Subject : BoatWind::GatewayCore<FakeCan> {
  using GatewayCore::port;
};

static BoatWind::WindSample measurement(uint32_t stamp) {
  BoatWind::WindSample s;
  s.stampMs = stamp;
  s.mps = 5;
  s.degrees = 90;
  s.valid = true;
  return s;
}

int main() {
  Subject gw;
  FakeCan &can = gw.port;
  auto s = measurement(0);
  assert(gw.service(0, s, 0) && can.opens == 0 && can.attempts == 0);
  gw.begin(0);
  gw.begin(1);
  assert(can.opens == 1);
  for (uint32_t t = 1; t <= 500; ++t) {
    assert(gw.service(t, s, 249));
    assert(can.attempts == int(t / 100));
    if (t >= 100) assert(can.sid == 249 && can.speed == 5 && can.angle == 90);
  }
  assert(can.polls == 500 && gw.drops() == 0);
  s = measurement(500);
  gw.service(600, s, 0);
  assert(can.sid == 0);
  can.busy = true;
  gw.service(700, s, 0);
  can.busy = false;
  gw.service(755, s, 0);
  assert(can.attempts == 7 && gw.drops() == 1);
  gw.service(1100, measurement(1000), 1);
  gw.service(1100, s, 0);
  assert(can.attempts == 8 && can.sid == 1 && gw.drops() == 4);

  Subject age;
  age.begin(0);
  age.service(1499, measurement(0), 11);
  assert(age.port.sid == 11 && age.port.attempts == 1);
  age.service(1500, measurement(0), 11);
  assert(age.port.sid == 255 && age.port.attempts == 2);
  s.valid = false;
  age.service(1600, s, 0);
  assert(age.port.sid == 255);
  s = measurement(1700);
  s.degrees = std::numeric_limits<float>::quiet_NaN();
  age.service(1700, s, 12);
  assert(age.port.sid == 255);
  age.service(1800, measurement(1800), 250);
  assert(age.port.sid == 255);
  age.service(1900, measurement(1900), 13);
  assert(age.port.sid == 13);

  Subject wrap;
  wrap.begin(UINT32_MAX - 49);
  wrap.port.unacked = true;
  s = measurement(UINT32_MAX - 20);
  wrap.service(49, s, 3);
  assert(wrap.port.attempts == 0);
  wrap.service(50, s, 3);
  assert(wrap.port.attempts == 1 && wrap.port.sid == 3);
  wrap.service(69, s, 3);
  assert(wrap.port.cancels == 0);
  wrap.service(70, s, 3);
  assert(wrap.port.cancels == 1 && wrap.drops() == 1);
  wrap.service(150, s, 3);
  s.valid = false;
  wrap.service(151, s, 3);
  assert(wrap.port.cancels == 2 && wrap.drops() == 2);

  Subject absent;
  absent.port.present = false;
  absent.begin(0);
  assert(absent.service(5000, s, 0) && absent.drops() == 50);
  assert(!absent.port.polls && !absent.port.attempts && absent.port.opens == 1);

  Subject claiming;
  claiming.begin(0);
  claiming.port.claiming = true;
  claiming.service(400, s, 0);
  assert(!claiming.drops() && !claiming.port.attempts && claiming.port.polls == 1);
  claiming.port.claiming = false;
  claiming.service(500, s, 0);
  assert(!claiming.drops() && claiming.port.attempts == 1);
  claiming.port.claiming = claiming.port.unacked = true;
  claiming.service(501, s, 0);
  assert(claiming.port.cancels == 1 && claiming.drops() == 1);

#if !BW_CAN
  BridgeGateway off;
  off.begin(0);
  assert(off.service(5000, s, 3) && off.drops() == 0);
#endif
}
