#include "Nav.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

// Keep the format strings off the Mega's small SRAM budget.
#if defined(__AVR__)
#include <avr/pgmspace.h>
#define NAV_EQUALS(s, tag) (memcmp_P(s, PSTR(tag), 3) == 0)
#define NAV_PRINT(s, size, fmt, ...) snprintf_P(s, size, PSTR(fmt), __VA_ARGS__)
#else
#define NAV_EQUALS(s, tag) (memcmp(s, tag, 3) == 0)
#define NAV_PRINT(s, size, fmt, ...) snprintf(s, size, fmt, __VA_ARGS__)
#endif

namespace Boat05 {
namespace {

constexpr uint32_t maxAge = 3000;
constexpr float rad = 0.01745329252f;

bool digit(char c) { return c >= '0' && c <= '9'; }

bool is(const char *s, char c) { return s[0] == c && !s[1]; }

int hexValue(char c) {
  if (digit(c)) return c - '0';
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;
}

// Reject empty fields, exponents, partial numbers and values beyond this profile.
bool number(const char *s, float &out, bool signedValue = false) {
  const bool negative = *s == '-';
  if (signedValue && (negative || *s == '+')) ++s;
  if (!digit(*s)) return false;
  uint16_t whole = 0;
  while (digit(*s)) {
    if (whole >= 2000) return false;
    whole = uint16_t(whole * 10 + (*s++ - '0'));
  }
  float value = float(whole);
  if (*s == '.') {
    ++s;
    if (!digit(*s)) return false;
    float weight = 0.1f;
    while (digit(*s)) {
      value += weight * float(*s++ - '0');
      weight *= 0.1f;
    }
  }
  out = negative ? -value : value;
  return !*s;
}

bool validTime(const char *s) {
  for (uint8_t i = 0; i < 6; ++i) if (!digit(s[i])) return false;
  if (s[0] > '2' || (s[0] == '2' && s[1] > '3') || s[2] > '5' || s[4] > '5') return false;
  s += 6;
  if (!*s) return true;
  if (*s++ != '.' || !digit(*s)) return false;
  while (digit(*s)) ++s;
  return !*s;
}

bool coordinate(const char *s, const char *hemisphere, bool latitude, float &out) {
  const uint8_t maxDeg = latitude ? 90 : 180;
  const bool minus = is(hemisphere, latitude ? 'S' : 'W');
  if (!minus && !is(hemisphere, latitude ? 'N' : 'E')) return false;
  unsigned degrees = 0;
  for (uint8_t i = 0; i < (latitude ? 2 : 3); ++i) {
    if (!digit(*s)) return false;
    degrees = degrees * 10 + unsigned(*s++ - '0');
  }
  float minutes;
  if (!digit(s[0]) || !digit(s[1]) || digit(s[2]) || !number(s, minutes) ||
      minutes >= 60 || degrees > maxDeg || (degrees == maxDeg && minutes != 0)) return false;
  out = float(degrees) + minutes / 60.0f;
  if (minus) out = -out;
  return true;
}

}  // namespace

void Nav::invalidateRmc() {
  data_.rmc = data_.sog = data_.cog = false;
  data_.waypoint = data_.vmg = false;
  data_.utc[0] = '\0';
}

const NavData &Nav::poll(uint32_t now) {
  if (data_.rmc && uint32_t(now - rmcAt_) >= maxAge) invalidateRmc();
  if (data_.gga && uint32_t(now - ggaAt_) >= maxAge) data_.gga = data_.altitude = false;
  if (data_.depth && uint32_t(now - depthAt_) >= maxAge) data_.depth = false;
  return data_;
}

void Nav::clearWaypoint() {
  target_ = data_.waypoint = data_.vmg = false;
}

bool Nav::setWaypoint(float latDeg, float lonDeg) {
  clearWaypoint();
  if (!(latDeg >= -90 && latDeg <= 90 && lonDeg >= -180 && lonDeg <= 180)) return false;
  targetLat_ = latDeg;
  targetLon_ = lonDeg;
  target_ = true;
  return true;
}

void Nav::project(float latDeg, float lonDeg) {
  // Tangential east/north components and dot product on the unit sphere.
  // atan2 keeps short distances stable compared to acos(dot).
  float dLon = targetLon_ - lonDeg;
  if (dLon > 180) dLon -= 360;
  if (dLon < -180) dLon += 360;
  const float a = latDeg * rad, b = targetLat_ * rad;
  const float sinA = sinf(a), cosA = cosf(a), sinB = sinf(b), cosB = cosf(b);
  const float along = cosB * cosf(dLon * rad);
  const float east = cosB * sinf(dLon * rad);
  const float north = cosA * sinB - sinA * along;
  const float length = sqrtf(east * east + north * north);
  // Exclude coincident/antipodal points within about 6 m and undefined polar north.
  if (length < 1e-6f || fabsf(latDeg) >= 90) return;
  const float angle = atan2f(east, north);
  data_.distanceNm = (6371000.0f / 1852.0f) * atan2f(length, sinA * sinB + cosA * along);
  float bearing = angle / rad;
  if (bearing < 0) bearing += 360;
  data_.bearingDeg = bearing >= 360 ? 0 : bearing;
  data_.waypoint = true;
  if (data_.sog && data_.cog) {
    data_.vmgKnots = data_.knots * cosf(data_.courseDeg * rad - angle);
    data_.vmg = true;
  }
}

bool Nav::feed(char byte, uint32_t now) {
  if (used_ && (byte == '$' || uint32_t(now - started_) >= 1000)) {
    ++counts_.bad;
    used_ = 0;
  }
  if (byte == '$') {
    started_ = now;
    cr_ = false;
    line_[used_++] = byte;
  } else if (!used_) {
    return false;
  } else if (cr_ && byte == '\n') {
    const bool active = finish(now);
    used_ = 0;
    return active;
  } else if (!cr_ && byte == '\r') {
    cr_ = true;
  } else if (cr_ || byte < ' ' || byte > '~' || used_ >= sizeof(line_)) {
    ++counts_.bad;
    used_ = 0;
  } else {
    line_[used_++] = byte;
  }
  return false;
}

bool Nav::finish(uint32_t now) {
  if (used_ < 10 || line_[6] != ',' || line_[used_ - 3] != '*') {
    ++counts_.bad;
    return false;
  }
  const int high = hexValue(line_[used_ - 2]), low = hexValue(line_[used_ - 1]);
  line_[used_ - 3] = '\0';
  uint8_t checksum = 0;
  for (uint8_t n = 1; line_[n]; ++n) {
    if (line_[n] == '*' || (n <= 5 && (line_[n] < 'A' || line_[n] > 'Z'))) {
      ++counts_.bad;
      return false;
    }
    checksum ^= uint8_t(line_[n]);
  }
  if (high < 0 || low < 0 || checksum != high * 16 + low) {
    ++counts_.bad;
    return false;
  }
  if (line_[1] == 'P') return false;
  const bool rmc = NAV_EQUALS(line_ + 3, "RMC");
  const bool gga = NAV_EQUALS(line_ + 3, "GGA");
  const bool dbt = NAV_EQUALS(line_ + 3, "DBT");
  if (!rmc && !gga && !dbt && !NAV_EQUALS(line_ + 3, "DPT")) return false;
  // Preserve empty fields. Index 1 matches the first field after the address.
  char *f[16] = {nullptr, line_ + 7};
  uint8_t n = 1;
  for (char *p = f[1]; *p; ++p) {
    if (*p != ',') continue;
    if (n == 15) {
      ++counts_.bad;
      return false;
    }
    *p = '\0';
    f[++n] = p + 1;
  }
  if (rmc) return readRmc(f, n, now);
  if (gga) readGga(f, n, now);
  else readDepth(f, n, dbt, now);
  return false;
}

bool Nav::readRmc(char **f, uint8_t n, uint32_t now) {
  if (n >= 2 && (is(f[2], 'V') || (n >= 12 && is(f[12], 'N')))) {
    invalidateRmc();
    ++counts_.invalid;
    return false;
  }
  if (n < 9 || n > 13 || !is(f[2], 'A') || !validTime(f[1])) {
    ++counts_.bad;
    return false;
  }
  const bool position = *f[3] || *f[4] || *f[5] || *f[6];
  float lat = 0, lon = 0, knots = 0, course = 0;
  if ((position && (!coordinate(f[3], f[4], true, lat) || !coordinate(f[5], f[6], false, lon))) ||
      (*f[7] && (!number(f[7], knots) || knots >= 1000)) ||
      (*f[8] && (!number(f[8], course) || course > 360))) {
    ++counts_.bad;
    return false;
  }
  invalidateRmc();
  memcpy(data_.utc, f[1], 6);
  data_.rmc = true;
  data_.sog = *f[7] != 0;
  data_.cog = *f[8] != 0;
  data_.knots = knots;
  data_.courseDeg = course == 360 ? 0 : course;
  if (target_ && position) project(lat, lon);
  memcpy(talker_, line_ + 1, 2);
  rmcAt_ = now;
  ++counts_.rmc;
  return true;
}

void Nav::readGga(char **f, uint8_t n, uint32_t now) {
  if (n >= 6 && is(f[6], '0')) {
    data_.gga = data_.altitude = false;
    ++counts_.invalid;
    return;
  }
  float altitude = 0;
  if (n < 10 || !validTime(f[1]) || f[6][0] < '1' || f[6][0] > '8' || f[6][1] ||
      !digit(f[7][0]) || (f[7][1] && (!digit(f[7][1]) || f[7][2])) ||
      (*f[9] && (!is(f[10], 'M') || !number(f[9], altitude, true)))) {
    ++counts_.bad;
    return;
  }
  data_.gga = true;
  data_.fix = uint8_t(f[6][0] - '0');
  data_.sats = uint8_t(f[7][0] - '0');
  if (f[7][1]) data_.sats = uint8_t(data_.sats * 10 + (f[7][1] - '0'));
  data_.altitude = *f[9] != 0;
  data_.altitudeM = altitude;
  ggaAt_ = now;
  ++counts_.gga;
}

void Nav::readDepth(char **f, uint8_t n, bool dbt, uint32_t now) {
  if (dbt ? (n < 4 || n > 6 || !is(f[4], 'M')) : (n > 4 || (n == 4 && *f[4]))) {
    ++counts_.bad;
    return;
  }
  const char *field = dbt ? f[3] : f[1];
  if (!*field) {
    data_.depth = false;
    ++counts_.invalid;
    return;
  }
  float depth;
  if (!number(field, depth) || depth > 12000) {
    ++counts_.bad;
    return;
  }
  data_.depth = true;
  data_.depthM = depth;
  depthAt_ = now;
  ++counts_.depth;
}

bool Nav::vtg(uint32_t now, char *out, size_t size) {
  if (!out || !size) return false;
  out[0] = '\0';
  poll(now);
  if (!data_.sog || !data_.cog) return false;
  // No magnetic course source. Leave that field empty. AVR printf omits %f.
  const unsigned track = unsigned(data_.courseDeg * 10 + 0.5f) % 3600;
  const unsigned speed = unsigned(data_.knots * 10 + 0.5f);
  const unsigned kmh = unsigned(data_.knots * 18.52f + 0.5f);
  const int n = NAV_PRINT(out, size, "$%c%cVTG,%u.%u,T,,M,%u.%u,N,%u.%u,K",
                          talker_[0], talker_[1], track / 10, track % 10,
                          speed / 10, speed % 10, kmh / 10, kmh % 10);
  if (n < 0 || size_t(n) + 6 > size) {
    out[0] = '\0';
    return false;
  }
  uint8_t sum = 0;
  for (int i = 1; i < n; ++i) sum ^= uint8_t(out[i]);
  NAV_PRINT(out + n, size - size_t(n), "*%02X\r\n", unsigned(sum));
  return true;
}

}  // namespace Boat05
