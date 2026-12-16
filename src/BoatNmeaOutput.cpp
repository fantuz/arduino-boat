#include "BoatNmeaOutput.h"

namespace BoatWind {

bool NmeaOutput::begin(const OutputConfig &config, uint32_t now, uint32_t firstDelayMs) {
  config_ = config;
  stats_ = OutputStats{};
  lastSlot_ = firstDelayMs ? now - (config.periodMs - firstDelayMs) : now;
  enabled_ = config.periodMs >= 100 && config.periodMs <= INT32_MAX &&
             firstDelayMs <= config.periodMs &&
             config.maxAgeMs > 0 && config.maxAgeMs <= INT32_MAX &&
             config.bowOffsetDeg >= -360 && config.bowOffsetDeg <= 360 &&
             (config.talker == Talker::WI || config.talker == Talker::II) &&
             (config.units == WindUnits::Knots || config.units == WindUnits::MetersPerSecond) &&
             (config.invalid == InvalidPolicy::Silent || config.invalid == InvalidPolicy::SendV);
  return enabled_;
}

// Values are limited to three integer digits and one decimal place.
static char *decimal(char *p, uint16_t tenths) {
  if (tenths >= 1000) *p++ = char('0' + tenths / 1000);
  if (tenths >= 100) *p++ = char('0' + tenths / 100 % 10);
  *p++ = char('0' + tenths / 10 % 10);
  *p++ = '.';
  *p++ = char('0' + tenths % 10);
  return p;
}

static char hexDigit(uint8_t value) {
  return char(value < 10 ? '0' + value : 'A' + value - 10);
}

const char *NmeaOutput::poll(uint32_t now, uint32_t sampleMs, bool valid,
                             float degrees, float metersPerSecond) {
  const uint32_t elapsed = now - lastSlot_;  // Unsigned subtraction survives millis() wrap.
  if (!enabled_ || elapsed < config_.periodMs) return nullptr;
  const uint32_t late = elapsed - config_.periodMs;
  if (late > stats_.maxLateMs) stats_.maxLateMs = late;
  const uint32_t slots = elapsed / config_.periodMs;
  stats_.missed += slots - 1;
  lastSlot_ += slots * config_.periodMs;  // Keep phase without replaying old samples.

  // Comparisons also exclude NaN and infinities before converting to integers.
  valid = valid && now - sampleMs < config_.maxAgeMs &&
          degrees >= 0 && degrees <= 360 &&
          metersPerSecond >= 0 && metersPerSecond <= 200;
  if (!valid && config_.invalid == InvalidPolicy::Silent) {
    ++stats_.suppressed;
    return nullptr;
  }

  const bool knots = config_.units == WindUnits::Knots;
  char *p = line_;
  *p++ = '$';
  *p++ = config_.talker == Talker::WI ? 'W' : 'I';
  *p++ = 'I';
  *p++ = 'M';
  *p++ = 'W';
  *p++ = 'V';
  *p++ = ',';
  if (valid) {
    float angle = degrees - config_.bowOffsetDeg;
    if (angle < 0) angle += 360;
    // Normalize after rounding so 359.99 also prints as 0.0.
    p = decimal(p, uint16_t(angle * 10 + 0.5f) % 3600);
  }
  *p++ = ',';
  *p++ = 'R';  // Relative wind only.
  *p++ = ',';
  if (valid) {
    const float speed = knots ? metersPerSecond * (3600.0f / 1852.0f) : metersPerSecond;
    p = decimal(p, uint16_t(speed * 10 + 0.5f));
  }
  *p++ = ',';
  *p++ = knots ? 'N' : 'M';
  *p++ = ',';
  *p++ = valid ? 'A' : 'V';  // Leave both measurements blank for an invalid pair.
  uint8_t checksum = 0;
  for (const char *q = line_ + 1; q != p; ++q) checksum ^= uint8_t(*q);
  *p++ = '*';
  *p++ = hexDigit(checksum >> 4);
  *p++ = hexDigit(checksum & 15);
  *p++ = '\r';
  *p++ = '\n';
  *p = '\0';
  ++stats_.produced;
  if (!valid) ++stats_.invalid;
  return line_;
}

}  // namespace BoatWind
