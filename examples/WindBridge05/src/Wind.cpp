#include "Wind.h"
#include <math.h>

namespace Boat04 {
using BoatWind::WindSample;

static const uint32_t expiryMs = 1500;

// Input is within one revolution of the target range. A tiny negative can
// round to 360 when adding a full turn on an AVR.
static float wrap(float angle) {
  if (angle < 0) angle += 360.0f;
  return angle >= 360.0f ? 0.0f : angle;
}

static float arc(float a, float b) {
  const float distance = fabsf(a - b);
  return distance > 180.0f ? 360.0f - distance : distance;
}

void Wind::begin(Source source, uint16_t bow10, uint16_t tauMs, uint16_t gateCms) {
  source_ = source;
  offset_ = source == Source::Listener ? 0.0f : bow10 / 10.0f;
  limit_ = source == Source::Listener ? 200.0f : source == Source::Analog ? 30.0f : 32.4f;
  tauMs_ = tauMs;
  gateCms_ = gateCms;
  sid_ = 255;
  sequence_ = 0;
  const bool configured = source <= Source::Demo && bow10 < 3600 &&
                          tauMs <= 10000 && gateCms <= 200;
  reject(configured ? Startup : BadConfig);
}

void Wind::reject(Reason why) {
  reason_ = why;
  flags_ = 0;
  strength_ = 0;
  raw_ = WindSample{};
  pair_ = WindSample{};
  // tracking() is now false. The next usable reading seeds both the
  // circular average and the two fixed-channel baselines from scratch.
}

void Wind::fail() {
  if (reason_ != BadConfig) reject(Failed);
}

const WindSample &Wind::poll(uint32_t now) {
  if (raw_.valid && now - raw_.stampMs >= expiryMs) reject(Stale);
  return pair_;
}

void Wind::checkRates(const WindSample &sample, uint32_t dt, bool continuing) {
  // Subtracting two rounded float readings can move an exact threshold
  // across the comparison (e.g. 2.6f - 0.6f < 2). Allow for rounding
  // at 360 degrees and 200 m/s, well below the local sensor resolution.
  const float angleSlack = 0.00005f, speedSlack = 0.00002f;
  flags_ = 0;
  if (continuing && dt) {
    // Use floats before multiplication, including on 16-bit int targets.
    const float seconds = static_cast<float>(dt) / 1000.0f;
    if (arc(sample.degrees, raw_.degrees) > 120.0f * seconds + angleSlack) flags_ |= FastTurn;
    if (fabsf(sample.mps - raw_.mps) > 8.0f * seconds + speedSlack) flags_ |= SpeedStep;
  }
  if (source_ != Source::Digital && source_ != Source::Analog) return;
  if (!continuing || sample.degrees != raw_.degrees) {
    angleSince_ = sample.stampMs;
    startingSpeed_ = sample.mps;
  }
  if (!continuing || sample.mps != raw_.mps) {
    speedSince_ = sample.stampMs;
    startingAngle_ = sample.degrees;
  }
  if (sample.stampMs - angleSince_ >= 60000UL &&
      fabsf(sample.mps - startingSpeed_) >= 2.0f - speedSlack)
    flags_ |= CheckVane;
  if (sample.stampMs - speedSince_ >= 60000UL &&
      arc(sample.degrees, startingAngle_) >= 45.0f - angleSlack)
    flags_ |= CheckCups;
}

void Wind::accept(uint32_t now, const WindSample &sample) {
  if (reason_ == BadConfig) return;
  if (!sample.valid) return fail();
  if (now - sample.stampMs >= expiryMs) return reject(Stale);
  // Ordered comparisons also exclude NaN and infinity.
  if (!(sample.degrees >= 0 && sample.degrees <= 360 &&
        sample.mps >= 0 && sample.mps <= limit_)) return reject(Range);

  // Add hysteresis in integer cm/s so the exact restart threshold passes.
  if (gateCms_ && sample.mps < (gateCms_ + (reason_ == Calm ? 10 : 0)) / 100.0f) {
    reject(Calm);
    raw_ = sample;
    return;
  }

  const uint32_t dt = sample.stampMs - raw_.stampMs;
  const bool continuing = tracking() && dt < expiryMs;
  WindSample reading = sample;
  reading.degrees = wrap(sample.degrees);
  checkRates(reading, dt, continuing);
  raw_ = reading;
  float heading = wrap(reading.degrees - offset_);
  strength_ = 1.0f;
  if (tauMs_) {
    const float rad = heading * 0.01745329252f;
    const float ux = cosf(rad), uy = sinf(rad);
    if (continuing) {
      // Retain the full vector length, even during disagreement. Only
      // observation times affect the weights, never the output deadlines.
      const float keep = expf(-static_cast<float>(dt) / tauMs_);
      x_ += (1.0f - keep) * (ux - x_);
      y_ += (1.0f - keep) * (uy - y_);
      strength_ = sqrtf(x_ * x_ + y_ * y_);
      if (strength_ < 0.25f) {
        reason_ = Dispersed;
        pair_ = WindSample{};
        return;
      }
      heading = wrap(atan2f(y_, x_) * 57.29577951f);
    } else {
      x_ = ux;
      y_ = uy;
    }
  }
  pair_ = reading;
  pair_.degrees = heading;
  reason_ = Valid;
  if (sid_ != 255) ++sequence_;
  sid_ = sid_ >= 249 ? 0 : uint8_t(sid_ + 1);
}

}  // namespace Boat04
