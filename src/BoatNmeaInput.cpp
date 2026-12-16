#include "BoatNmeaInput.h"
#include <string.h>

namespace BoatWind {
namespace {

int hexDigit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;
}

// Only unsigned decimal fields. Reject partial parses, signs, NaN and exponents.
bool decimal(const char *s, float &out) {
  if (*s < '0' || *s > '9') return false;
  uint16_t whole = 0;
  while (*s >= '0' && *s <= '9') {
    whole = uint16_t(whole * 10 + (*s++ - '0'));
    if (whole > 999) return false;  // Even 200 m/s is only 720 km/h.
  }
  out = float(whole);
  if (*s == '.') {
    ++s;
    if (*s < '0' || *s > '9') return false;
    float place = 0.1f;
    while (*s >= '0' && *s <= '9') {
      out += float(*s++ - '0') * place;
      place *= 0.1f;
    }
  }
  return !*s;
}

}  // namespace

bool NmeaInput::fresh(uint32_t nowMs, uint32_t maxAgeMs) const {
  if (valid_ && uint32_t(nowMs - received_) >= maxAgeMs) valid_ = false;
  return valid_;
}

bool NmeaInput::feed(char byte, uint32_t nowMs) {
  if (used_ && (byte == '$' || uint32_t(nowMs - started_) >= 1000)) {
    ++stats_.malformed;
    used_ = 0;
  }
  if (byte == '$') {
    cr_ = false;
    started_ = nowMs;
    line_[used_++] = byte;
  } else if (!used_) {
    return false;  // Noise or discarded frame. Wait for '$' to resync.
  } else if (cr_ && byte == '\n') {
    const bool updated = finish(nowMs);
    used_ = 0;
    return updated;
  } else if (!cr_ && byte == '\r') {
    cr_ = true;
  } else if (cr_ || byte < ' ' || byte > '~') {
    ++stats_.malformed;
    used_ = 0;
  } else if (used_ == sizeof(line_)) {
    ++stats_.overflow;
    used_ = 0;
  } else {
    line_[used_++] = byte;
  }
  return false;
}

bool NmeaInput::finish(uint32_t nowMs) {
  if (used_ < 10 || line_[6] != ',' || line_[used_ - 3] != '*') {
    ++stats_.malformed;
    return false;
  }
  const int hi = hexDigit(line_[used_ - 2]), lo = hexDigit(line_[used_ - 1]);
  line_[used_ - 3] = '\0';
  uint8_t checksum = 0;
  for (uint8_t i = 1; line_[i]; ++i) {
    if (line_[i] == '*' || (i <= 5 && (line_[i] < 'A' || line_[i] > 'Z'))) {
      ++stats_.malformed;
      return false;
    }
    checksum ^= uint8_t(line_[i]);
  }
  if (hi < 0 || lo < 0 || checksum != hi * 16 + lo) {
    ++stats_.badChecksum;
    return false;
  }
  const char *type = line_ + 3;
  if (line_[1] == 'P') ++stats_.other;  // Proprietary prefix, not a talker ID.
  else if (!memcmp(type, "MWV", 3)) return decodeWind(nowMs);
  else if (!memcmp(type, "VPW", 3)) ++stats_.vpw;
  else if (!memcmp(type, "RMC", 3)) ++stats_.rmc;
  else if (!memcmp(type, "VTG", 3)) ++stats_.vtg;
  else if (!memcmp(type, "VHW", 3)) ++stats_.vhw;
  else ++stats_.other;
  return false;
}

bool NmeaInput::decodeWind(uint32_t nowMs) {
  // Split in place and retain empty fields in invalid-status reports.
  char *fields[5] = {line_ + 7};
  uint8_t count = 1;
  for (char *p = fields[0]; *p; ++p) {
    if (*p != ',') continue;
    if (count == 5) {
      ++stats_.malformed;
      return false;
    }
    *p = '\0';
    fields[count++] = p + 1;
  }
  if (count != 5 || (strcmp(fields[1], "R") && strcmp(fields[1], "T"))) {
    ++stats_.malformed;
    return false;
  }
  const bool relative = fields[1][0] == 'R';
  if (!strcmp(fields[4], "V")) {
    ++stats_.invalid;
    if (relative) valid_ = false;
    return false;
  }

  float angle, speed;
  if (strcmp(fields[4], "A") || !decimal(fields[0], angle) || angle > 360 ||
      !decimal(fields[2], speed) || !fields[3][0] || fields[3][1]) {
    ++stats_.malformed;
    return false;
  }
  switch (fields[3][0]) {
    case 'M': break;
    case 'K': speed /= 3.6f; break;
    case 'N': speed *= 1852.0f / 3600.0f; break;
    default: ++stats_.malformed; return false;
  }
  if (speed > 200.0f) {  // Project guard, not an NMEA protocol limit.
    ++stats_.malformed;
    return false;
  }
  if (!relative) {
    ++stats_.theoretical;
    return false;
  }
  ++stats_.apparent;
  angle_ = angle == 360 ? 0 : angle;
  speed_ = speed;
  received_ = nowMs;
  talker_[0] = line_[1];
  talker_[1] = line_[2];
  valid_ = true;
  return true;
}

}  // namespace BoatWind
