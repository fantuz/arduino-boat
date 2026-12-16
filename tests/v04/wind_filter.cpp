#include "Wind.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>

using Boat04::Source;
using Boat04::Wind;
using BoatWind::WindSample;

static WindSample update(Wind &w, uint32_t stamp, float angle, float speed,
                         uint32_t latency = 0) {
  WindSample s;
  s.valid = true;
  s.stampMs = stamp;
  s.degrees = angle;
  s.mps = speed;
  w.accept(stamp + latency, s);
  return w.poll(stamp + latency);
}

static void nearAngle(const WindSample &s, float expected, float tolerance = 0.001f) {
  assert(s.valid && s.degrees >= 0 && s.degrees < 360);
  const float diff = std::fabs(s.degrees - expected);
  assert(diff < tolerance || 360.0f - diff < tolerance);
}

static void filtering() {
  Wind w;
  w.begin(Source::Digital, 0, 1000, 50);
  assert(!w.poll(0).valid && w.reason() == Wind::Startup && w.sid() == 255);
  nearAngle(update(w, 0, 359, 3), 359);
  nearAngle(update(w, 500, 1, 4), 359.787f);
  assert(w.poll(500).mps == 4 && !w.warnings());
  assert(w.raw().degrees == 1 && w.strength() > 0.999f);
  w.fail();
  nearAngle(update(w, 1000, 0, 5), 0);
  const uint32_t before = w.sequence();
  assert(!update(w, 1500, 180, 5).valid);
  assert(w.reason() == Wind::Dispersed && w.sid() == 255 && w.sequence() == before);
  assert(w.strength() > 0.212f && w.strength() < 0.214f && w.warnings() == Wind::FastTurn);
  assert(!w.poll(1999).valid);
  nearAngle(update(w, 2000, 180, 5), 180);
  assert(w.sequence() == before + 1 && w.strength() > 0.26f);
  w.fail();
  nearAngle(update(w, 2500, 0, 5), 0);
  assert(!update(w, 3000, 180, 5).valid);
  assert(!w.poll(4500).valid && w.reason() == Wind::Stale);
  nearAngle(update(w, 4501, 100, 4), 100);
}

static void observationTiming() {
  // A fixed target over one second, sampled at three different rates.
  Wind full, split, dense;
  const uint32_t start = UINT32_MAX - 499;
  full.begin(Source::Digital, 0, 1000, 0);
  split.begin(Source::Digital, 0, 1000, 0);
  dense.begin(Source::Digital, 0, 1000, 0);
  update(full, start, 0, 4, 170);
  update(split, start, 0, 4);
  update(dense, start, 0, 4);
  nearAngle(update(split, 0, 90, 4, 33), 32.97233f);
  for (uint32_t i = 1; i <= 1000; ++i) update(dense, start + i, 90, 4);
  nearAngle(update(full, 500, 90, 4, 10), 59.80159f);
  nearAngle(update(split, 500, 90, 4, 180), 59.80159f);
  nearAngle(dense.poll(500), 59.80159f, 0.002f);
  assert(full.poll(700).stampMs == 500 && split.poll(700).stampMs == 500);
  for (uint32_t t = 1000; t <= 2500; t += 500) update(split, t, 90, 4);
  nearAngle(split.poll(2500), 87.00069f);
  // A stale gap resets history even when no outputs polled during the gap.
  nearAngle(update(split, 4000, 270, 4), 270);
  assert(!split.warnings());
}

static void limitsAndOffsets() {
  Wind w;
  w.begin(Source::Digital, 100, 0, 0);
  nearAngle(update(w, 0, 10, 0), 0);
  nearAngle(update(w, 500, 0, 32.4f), 350);
  nearAngle(update(w, 1000, 360, 2), 350);
  assert(!update(w, 1500, 0, 32.5f).valid && w.reason() == Wind::Range);
  assert(!update(w, 2000, 361, 1).valid && !update(w, 2100, -0.1f, 1).valid);
  assert(!update(w, 2200, 0, -0.1f).valid);
  assert(!update(w, 2300, std::numeric_limits<float>::quiet_NaN(), 3).valid);
  assert(!update(w, 2400, 0, std::numeric_limits<float>::infinity()).valid);
  assert(!update(w, 2500, 0, 3, 1500).valid && w.reason() == Wind::Stale);
  w.begin(Source::Analog, 3599, 10000, 80);
  nearAngle(update(w, 0, 0, 30), 0.1f);
  assert(!update(w, 500, 0, 30.1f).valid && w.reason() == Wind::Range);
  nearAngle(update(w, 1000, 110, 1), 110.1f);
  w.begin(Source::Listener, 100, 0, 0);
  nearAngle(update(w, 0, 90, 200), 90);
  nearAngle(update(w, 100, 360, 0), 0);
  assert(!update(w, 200, 0, 201).valid);
  w.begin(Source::Demo, 0, 0, 0);
  assert(w.source() == Source::Demo && !w.poll(0).valid);
  nearAngle(update(w, 0, 270, 3), 270);
  w.begin(Source::Digital, 3600, 1000, 50);
  w.fail();
  assert(!update(w, 1, 1, 1).valid && w.reason() == Wind::BadConfig);
  w.begin(Source::Digital, 0, 10001, 50);
  assert(w.reason() == Wind::BadConfig);
  w.begin(Source::Digital, 0, 0, 201);
  assert(w.reason() == Wind::BadConfig);
}

static void calm(Source src, uint16_t gate) {
  Wind w;
  w.begin(src, 0, 1000, gate);
  assert(update(w, 0, 0, gate / 100.0f).valid);
  assert(!update(w, 500, 20, 0.1f).valid && w.reason() == Wind::Calm);
  assert(w.raw().mps == 0.1f && w.strength() == 0);
  Wind calmGap = w;
  assert(!calmGap.poll(2000).valid && calmGap.reason() == Wind::Stale);
  assert(!calmGap.raw().valid);
  assert(!update(w, 1000, 40, gate / 100.0f).valid);
  assert(!update(w, 1500, 60, (gate + 9) / 100.0f).valid);
  nearAngle(update(w, 2000, 90, (gate + 10) / 100.0f), 90);
  assert(!w.warnings() && w.sid() == 1);
}

static void rates() {
  Wind w;
  w.begin(Source::Digital, 250, 1000, 0);
  update(w, 0, 350, 1);
  update(w, 500, 50, 5);
  assert(!w.warnings());  // Exactly 120 degrees/s and 8 m/s per second
  const WindSample gust = update(w, 1000, 140, 10);
  assert(gust.valid && gust.mps == 10 && w.warnings() == (Wind::FastTurn | Wind::SpeedStep));
  update(w, 2000, 260, 2);
  assert(!w.warnings());  // 120 * 1000 must not overflow on AVR
  update(w, 3000, 21, 2);
  assert(w.warnings() == Wind::FastTurn);
  w.fail();
  update(w, 3500, 4.3f, 4.1f);
  update(w, 4000, 64.3f, 8.1f);
  assert(!w.warnings());  // Decimal sensor values at both rate boundaries
  update(w, 4500, 124.4f, 12.2f);
  assert(w.warnings() == (Wind::FastTurn | Wind::SpeedStep));
}

static void fixedChannels(Source src, float angle, float speed, uint8_t expected,
                          float initialAngle = 0, float initialSpeed = 3) {
  Wind w;
  w.begin(src, 0, 1000, 0);
  const uint32_t start = UINT32_MAX - 20000;
  for (uint32_t t = 0; t < 60000; t += 500) {
    assert(update(w, start + t, initialAngle, initialSpeed).valid);
    assert(!w.warnings());
  }
  assert(update(w, start + 60000, angle, speed).valid);
  assert(w.warnings() == expected);
  w.fail();
  assert(!w.warnings() && w.reason() == Wind::Failed);
  assert(update(w, start + 60500, angle, speed).valid && !w.warnings());
}

static void publication() {
  Wind w;
  w.begin(Source::Listener, 0, 1000, 0);
  uint32_t t = UINT32_MAX - 127;
  for (uint32_t i = 0; i <= 250; ++i) {
    if (i) t += 500;
    update(w, t, 90, 5);
    for (uint32_t delay = 0; delay < 500; delay += 10) {
      const WindSample &s = w.poll(t + delay);
      assert(s.valid && s.stampMs == t && w.sid() == i % 250 && w.sequence() == i);
    }
  }
  assert(w.poll(t + 1499).valid && !w.poll(t + 1500).valid);
  assert(!w.poll(t).valid && w.reason() == Wind::Stale && w.sid() == 255);
  nearAngle(update(w, t + 2000, 270, 1), 270);
  assert(w.sid() == 1 && w.sequence() == 251);
  w.accept(t + 2100, WindSample{});
  assert(!w.poll(t + 2100).valid && w.reason() == Wind::Failed);
  nearAngle(update(w, t + 2200, 40, 1), 40);
  assert(w.sid() == 2 && w.sequence() == 252);
}

int main() {
  filtering();
  observationTiming();
  limitsAndOffsets();
  calm(Source::Digital, 50);
  calm(Source::Analog, 80);
  rates();
  fixedChannels(Source::Digital, 360, 3, 0);
  fixedChannels(Source::Digital, 360, 5, Wind::CheckVane);
  fixedChannels(Source::Analog, 315, 3, Wind::CheckCups);
  fixedChannels(Source::Listener, 315, 3, 0);
  fixedChannels(Source::Digital, 0, 2.6f, Wind::CheckVane, 0, 0.6f);
  fixedChannels(Source::Digital, 64.2f, 3, Wind::CheckCups, 19.2f);
  publication();
  std::puts("v0.4 circular wind and plausibility tests passed");
}
