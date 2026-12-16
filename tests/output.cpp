// Compile with src/BoatNmeaOutput.cpp. No Arduino libraries or hardware required.
#include "BoatNmeaOutput.h"
#include <cassert>
#include <cstring>
#include <iostream>
#include <limits>

using namespace BoatWind;

static void expect(const char *actual, const char *wanted) {
  assert(actual && std::strcmp(actual, wanted) == 0);
  assert(std::strlen(actual) <= 29);
}

static void testFormatting() {
  NmeaOutput out;
  OutputConfig cfg;
  assert(!out.poll(1000, 1000, true, 0, 0));  // Must explicitly start.
  assert(out.begin(cfg, 0));
  expect(out.poll(1000, 1000, true, 65.5f, 3.7f), "$WIMWV,65.5,R,7.2,N,A*10\r\n");
  expect(out.poll(2000, 2000, true, 359.9f, 200), "$WIMWV,359.9,R,388.8,N,A*2E\r\n");
  expect(out.poll(3000, 3000, true, 360, 0), "$WIMWV,0.0,R,0.0,N,A*23\r\n");
  expect(out.poll(4000, 4000, true, 359.99f, 0), "$WIMWV,0.0,R,0.0,N,A*23\r\n");

  cfg.talker = Talker::II;
  cfg.units = WindUnits::MetersPerSecond;
  cfg.bowOffsetDeg = 90;
  cfg.invalid = InvalidPolicy::SendV;
  assert(out.begin(cfg, 0));
  expect(out.poll(1000, 1000, true, 0, 3.7f), "$IIMWV,270.0,R,3.7,M,A*3F\r\n");
  expect(out.poll(2000, 2000, true, 90, 32.4f), "$IIMWV,0.0,R,32.4,M,A*0B\r\n");
  expect(out.poll(3000, 3000, false, 90, 32.4f), "$IIMWV,,R,,M,V*29\r\n");
  cfg.bowOffsetDeg = -30;
  assert(out.begin(cfg, 0));
  expect(out.poll(1000, 1000, true, 350, 3.7f), "$IIMWV,20.0,R,3.7,M,A*08\r\n");
}

static void testInvalid() {
  NmeaOutput out;
  OutputConfig cfg;
  const float nan = std::numeric_limits<float>::quiet_NaN();
  const float inf = std::numeric_limits<float>::infinity();
  assert(out.begin(cfg, 0));
  assert(!out.poll(1000, 1000, false, 45, 8));  // Explicit read failure.
  assert(!out.poll(2000, 500, true, 45, 8));    // Age equals limit.
  assert(!out.poll(3000, 3001, true, 45, 8));   // Future timestamp.
  assert(out.stats().suppressed == 3 && out.stats().produced == 0);

  cfg.invalid = InvalidPolicy::SendV;
  assert(out.begin(cfg, 0));
  const char *blank = "$WIMWV,,R,,N,V*34\r\n";
  expect(out.poll(1000, 1000, true, -1, 0), blank);
  expect(out.poll(2000, 2000, true, 361, 0), blank);
  expect(out.poll(3000, 3000, true, 0, -1), blank);
  expect(out.poll(4000, 4000, true, 0, 201), blank);
  expect(out.poll(5000, 5000, true, nan, 0), blank);
  expect(out.poll(6000, 6000, true, 0, inf), blank);
  expect(out.poll(7000, 5500, true, 90, 32.4f), blank);
  expect(out.poll(8000, 6501, true, 90, 32.4f), "$WIMWV,90.0,R,63.0,N,A*2F\r\n");
  assert(out.stats().invalid == 7 && out.stats().produced == 8);
  assert(out.stats().suppressed == 0);

  cfg.periodMs = 0;
  assert(!out.begin(cfg, 0));
  assert(!out.poll(1000, 1000, true, 0, 0));
  cfg.periodMs = 99;
  assert(!out.begin(cfg, 0));
  cfg.periodMs = 500;
  assert(!out.begin(cfg, 0, 501));
  assert(out.begin(cfg, 0, 125));
  assert(!out.poll(124, 0, true, 0, 0));
  assert(out.poll(125, 0, true, 0, 0));
  assert(out.poll(625, 500, true, 0, 0));
  cfg.maxAgeMs = 0;
  assert(!out.begin(cfg, 0));
  cfg.maxAgeMs = 1500;
  cfg.bowOffsetDeg = nan;
  assert(!out.begin(cfg, 0));
  cfg.bowOffsetDeg = 0;
  cfg.units = static_cast<WindUnits>(99);
  assert(!out.begin(cfg, 0));
}

static void testClock() {
  NmeaOutput out;
  OutputConfig cfg;
  cfg.periodMs = 500;
  const uint32_t start = UINT32_MAX - 299;
  assert(out.begin(cfg, start));
  assert(!out.poll(199, start, true, 0, 0));
  assert(out.poll(200, start, true, 0, 0));  // Both clocks wrapped.
  assert(out.poll(700, start, true, 0, 0));  // Same measurement still fresh.
  assert(!out.poll(1200, start, true, 0, 0));
  assert(out.stats().suppressed == 1);
  assert(out.poll(2850, 2820, true, 0, 0));  // Skip 1700 and 2200.
  assert(!out.poll(2850, 2820, true, 0, 0));
  assert(!out.poll(3199, 3100, true, 0, 0));
  assert(out.poll(3200, 3100, true, 0, 0));  // Retain original phase.
  assert(out.stats().missed == 2 && out.stats().maxLateMs == 1150);

  // Four updates per second for an hour, polled at uneven intervals.
  cfg.periodMs = 250;
  assert(out.begin(cfg, 0));
  for (uint32_t now = 0; now < 3600000; now += 7) {
    out.poll(now, now, true, 90, 10);
  }
  assert(out.stats().produced == 14399);
  assert(out.stats().maxLateMs == 6 && out.stats().missed == 0);
}

int main() {
  testFormatting();
  testInvalid();
  testClock();
  std::cout << "NMEA output tests passed\n";
}
