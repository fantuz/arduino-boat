#pragma once
#include "Arduino.h"
// An absent IMU on a panel must not block the bridge.
class TwoWire {
 public:
  int begins = 0;
  void begin() { ++begins; }
  void setWireTimeout(uint32_t t, bool reset) { assert(t && reset); }
  bool getWireTimeoutFlag() { return false; }
  void clearWireTimeoutFlag() {}
  void beginTransmission(uint8_t) { assert(model::driver == LOW); }
  void write(uint8_t) {}
  int endTransmission(bool = true) { return 2; }
  int requestFrom(uint8_t, uint8_t) { return 0; }
  int read() { return -1; }
};
inline TwoWire Wire;
