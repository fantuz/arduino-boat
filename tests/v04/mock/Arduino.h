#pragma once
// Keep the v0.2 serial/ADC model unchanged. Add the boot jumper and DE pin.
#include "../../mega/Arduino.h"
constexpr int INPUT_PULLUP = 2;
namespace model {
inline bool service = false;
inline int driver = LOW;
inline void mode(int pin, int mode) {
  if (pin == 22) assert(mode == INPUT_PULLUP);
  else assert((pin == 7 || pin == LED_BUILTIN) && mode == OUTPUT);
}
inline void writePin(int pin, int level) {
  if (pin == 7) driver = level;
  else digitalWrite(pin, level);
}
}
inline int digitalRead(int pin) { assert(pin == 22); return model::service ? LOW : HIGH; }
#define pinMode model::mode
#define digitalWrite model::writePin
