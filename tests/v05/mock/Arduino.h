#pragma once
#include "../../mega/Arduino.h"
constexpr int A15 = 69, INPUT_PULLUP = 2, CHANGE = 1, TXC2 = 6, UDRIE2 = 5;
inline int UCSR2A, UCSR2B;
namespace model {
inline bool service = false;
inline int driver = LOW, a = HIGH, b = HIGH, key = HIGH;
inline void (*change)() = nullptr;
inline bool masked = false;
inline void mode(int pin, int direction) {
  if (pin == A15 || pin == 2 || pin == 18 || pin == 19) assert(direction == INPUT_PULLUP);
  else assert((pin == 7 || pin == LED_BUILTIN) && direction == OUTPUT);
}
inline void writePin(int pin, int level) {
  if (pin == 7) driver = level;
  else digitalWrite(pin, level);
}
}
inline int digitalRead(int pin) {
  if (pin == A15) return model::service ? LOW : HIGH;
  if (pin == 19) return model::a;
  if (pin == 18) return model::b;
  assert(pin == 2);
  return model::key;
}
inline int digitalPinToInterrupt(int pin) { return pin; }
inline void attachInterrupt(int pin, void (*handler)(), int mode) {
  assert((pin == 18 || pin == 19) && mode == CHANGE);
  model::change = handler;
}
inline void noInterrupts() { model::masked = true; }
inline void interrupts() { assert(model::masked); model::masked = false; }
#define pinMode model::mode
#define digitalWrite model::writePin
