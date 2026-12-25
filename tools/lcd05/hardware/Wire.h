#pragma once
#include "Arduino.h"
#include <math.h>

// Emulate just the LSM9DS1 registers read by MegaMotion. Produce body axes
// from synthetic roll, pitch, magnetic heading and vertical angular velocity.
// The regular firmware still probes both chips and estimates attitude.
class TwoWire {
  int16_t accel[3]{}, gyro[3]{}, mag[3]{};
  uint8_t address = 0, reg = 0, index = 0;
  bool present = true;
 public:
  void begin() {}
  void setWireTimeout(uint32_t, bool) {}
  void clearWireTimeoutFlag() {}
  bool getWireTimeoutFlag() { return false; }
  void beginTransmission(uint8_t addr) { address = addr; }
  void write(uint8_t value) { reg = value; }
  int endTransmission(bool = true) { return present ? 0 : 2; }
  int requestFrom(uint8_t, uint8_t n) { index = 0; return n; }
  int read() {
    if (reg == 0x0f) return address == 0x6b ? 0x68 : 0x3d;
    if (reg == 0x17) return 3;
    if (reg == 0x27) return 8;
    const auto axes = reg == 0x28 ? accel : reg == 0x18 ? gyro : mag;
    const int i = index++;
    return i >= 6 ? -1 : (uint16_t(axes[i/2]) >> (8*(i%2))) & 255;
  }
  void update(bool enabled, float roll, float pitch, float heading, float z) {
    present = enabled;
    if (!present) return;
    const float rad = .01745329252f;
    const float sr = sinf(roll*rad), cr = cosf(roll*rad);
    const float sp = sinf(pitch*rad), cp = cosf(pitch*rad);
    accel[0] = lroundf(sp/.000061f);
    accel[1] = lroundf(sr*cp/.000061f);
    accel[2] = lroundf(cr*cp/.000061f);
    gyro[2] = lroundf(z/.00875f);
    const float forward = 40*cosf(heading*rad)/.014f, port = 40*sinf(heading*rad)/.014f;
    mag[0] = lroundf(-cp*forward);
    mag[1] = lroundf(cr*port - sp*sr*forward);
    mag[2] = lroundf(-sr*port - sp*cr*forward);
  }
};
inline TwoWire Wire;
