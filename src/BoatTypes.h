#pragma once
#include <stdint.h>

namespace BoatWind {

// Use -1 for auto direction. A manual board must expose one direction input,
// e.g. DE tied to active-low /RE. Confirm the pin and polarity on that board.
struct Adapter {
  int8_t directionPin;
  bool transmitHigh;
};

enum class Vane { V1, V2 };

struct Reading {
  uint16_t raw;
  float value;             // Degrees clockwise from the index, or m/s.
  const char *error;       // Null on success. Ignore value on failure.
};

}  // namespace BoatWind
