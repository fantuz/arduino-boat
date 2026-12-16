#pragma once
#include "BoatTypes.h"

namespace BoatWind {

inline uint16_t crc16(const uint8_t *bytes, uint8_t length) {
  uint16_t crc = 0xffff;
  while (length--) {
    crc ^= *bytes++;
    for (uint8_t bit = 0; bit < 8; ++bit) {
      crc = (crc >> 1) ^ ((crc & 1) ? 0xa001 : 0);
    }
  }
  return crc;
}

inline Reading decodeVane(uint16_t raw, Vane revision) {
  const bool sectors = revision == Vane::V1;
  if (raw > (sectors ? 15 : 3600)) return {raw, 0, "out of range"};
  return {raw, sectors ? raw * 22.5f : (raw % 3600) / 10.0f, nullptr};
}

inline Reading decodeSpeed(uint16_t raw) {
  if (raw > 324) return {raw, 0, "out of range"};
  return {raw, raw / 10.0f, nullptr};
}

inline Reading decodeAnalog(uint16_t raw, float referenceVolts) {
  // SEN0170 voltage output with a 10k series and 20k shunt divider.
  const float volts = (raw / 1023.0f) * referenceVolts * 1.5f;
  if (!(referenceVolts > 0 && volts >= 0 && volts <= 5.0f)) return {raw, 0, "check A0"};
  return {raw, volts * 6.0f, nullptr};
}

}  // namespace BoatWind
