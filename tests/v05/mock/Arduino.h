#pragma once
#include "../../mega/Arduino.h"
#include "../../../examples/WindBridge05/Pins.h"
constexpr int INPUT_PULLUP = 2, CHANGE = 1, TXC2 = 6, UDRIE2 = 5;
inline int UCSR2A, UCSR2B;
namespace model {
inline bool service = false;
inline int driver = LOW, a = HIGH, b = HIGH, key = HIGH;
inline void (*change)() = nullptr;
inline bool masked = false;
inline void mode(int pin, int direction) {
  if (pin == Pins05::service || pin == Pins05::pageButton ||
      pin == Pins05::encoderA || pin == Pins05::encoderB) assert(direction == INPUT_PULLUP);
  else assert((pin == Pins05::manualDE || pin == LED_BUILTIN) && direction == OUTPUT);
}
inline void writePin(int pin, int level) {
  if (pin == Pins05::manualDE) driver = level;
  else digitalWrite(pin, level);
}
}
inline int digitalRead(int pin) {
  if (pin == Pins05::service) return model::service ? LOW : HIGH;
  if (pin == Pins05::encoderA) return model::a;
  if (pin == Pins05::encoderB) return model::b;
  assert(pin == Pins05::pageButton);
  return model::key;
}
inline int digitalPinToInterrupt(int pin) { return pin; }
inline void attachInterrupt(int pin, void (*handler)(), int mode) {
  assert((pin == Pins05::encoderA || pin == Pins05::encoderB) && mode == CHANGE);
  model::change = handler;
}
inline void noInterrupts() { model::masked = true; }
inline void interrupts() { assert(model::masked); model::masked = false; }
#define pinMode model::mode
#define digitalWrite model::writePin
