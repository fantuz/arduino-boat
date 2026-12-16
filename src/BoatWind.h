#pragma once
#include <Arduino.h>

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

void begin(Adapter adapter);
Reading readVane(Vane revision);          // SEN0482, Modbus ID 2
Reading readCups(uint8_t id);             // SEN0483, normally 3
Reading readAnalogCups(uint8_t pin, float referenceVolts);  // SEN0170, 10k/20k

// One persistent write. Only for a physically isolated SEN0483 at ID 2.
// Null indicates a valid acknowledgment. Always verify after power cycling.
const char *assignCupsId3();

// Console helpers shared by the two examples.
const char *nextCommand();
void report(const Reading &angle, const Reading &speed);

}  // namespace BoatWind
