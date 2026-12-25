#pragma once

#include <math.h>
#include <stdint.h>

namespace Boat05 {

// Two transitions per step, latching at 00 and 11 like the earlier TWO03 knob.
// Call edge on both CHANGE interrupts. Never draw or touch Wire from the ISR.
class Encoder {
 public:
  void begin(bool a, bool b) {
    previous = bits(a, b);
    partial = 0;
    ticks = 0;
  }

  void edge(bool a, bool b) {
    const uint8_t next = bits(a, b);
    const uint8_t old = previous;
    previous = next;
    if (old == next) return;
    if ((old ^ next) == 3) {
      partial = 0;  // Missed edge. Synchronize without inventing direction.
      return;
    }
    partial += ((old >> 1) ^ (next & 1)) ? 1 : -1;
    if (next == 0 || next == 3) {
      if (partial == 2 && ticks < 127) ++ticks;
      if (partial == -2 && ticks > -127) --ticks;
      partial = 0;
    }
  }

  // Call with both encoder interrupts masked for the read and clear.
  int8_t take() {
    const int8_t result = ticks;
    ticks = 0;
    return result;
  }

 private:
  static uint8_t bits(bool a, bool b) { return uint8_t((a ? 2 : 0) | (b ? 1 : 0)); }
  volatile uint8_t previous = 0;
  volatile int8_t partial = 0, ticks = 0;
};

class Button {
 public:
  // Active-low input converted to true = down. Suppress a held key at boot.
  bool press(uint32_t now, bool down) {
    if (!started) {
      started = true;
      raw = stable = down;
      changed = now;
    } else if (down != raw) {
      raw = down;
      changed = now;
    } else if (raw != stable && now - changed >= 30) {
      stable = raw;
      return stable;
    }
    return false;
  }

 private:
  uint32_t changed = 0;
  bool raw = false, stable = false, started = false;
};

struct MotionAxes {
  int16_t x, y, z;
};

struct Attitude {
  bool valid = false, magnetic = false;
  float roll = 0, pitch = 0, heading = 0;  // Degrees
  float gyroX = 0, gyroY = 0, gyroZ = 0;   // Raw body-axis rates, degrees/s
  uint32_t stampMs = 0;
};

// Quasi-static bench indications only. No declination, vessel calibration,
// gyro integration or steering output. Inputs are native LSM9DS1 samples.
inline Attitude estimate(uint32_t now, MotionAxes accel, MotionAxes gyro, MotionAxes mag) {
  Attitude a;
  a.stampMs = now;
  a.gyroX = gyro.x * 0.00875f;
  a.gyroY = gyro.y * 0.00875f;
  a.gyroZ = gyro.z * 0.00875f;
  const float x = accel.x * 0.000061f, y = accel.y * 0.000061f, z = accel.z * 0.000061f;
  const float yz = sqrtf(y * y + z * z);
  const float magnitude = sqrtf(x * x + yz * yz);
  // Reject large disturbances and near-vertical poses with undefined roll.
  if (magnitude < 0.75f || magnitude > 1.25f || yz < 0.1f) return a;
  const float degreesPerRad = 57.29577951f;
  a.roll = atan2f(y, z) * degreesPerRad;
  a.pitch = atan2f(x, yz) * degreesPerRad;
  a.valid = true;

  // The magnetic X axis is reversed relative to the accelerometer. Resolve
  // field in microtesla along projected +X (bow) and horizontal +Y (port).
  const float mx = mag.x * -0.014f, my = mag.y * 0.014f, mz = mag.z * 0.014f;
  const float field2 = mx * mx + my * my + mz * mz;
  const float forward = (mx * yz - x * (my * y + mz * z) / yz) / magnitude;
  const float port = (my * z - mz * y) / yz;
  if (field2 < 100 || field2 > 12100 || forward * forward + port * port < 4) return a;
  a.heading = atan2f(port, forward) * degreesPerRad;
  if (a.heading < 0) a.heading += 360;
  if (a.heading >= 360) a.heading = 0;
  a.magnetic = true;
  return a;
}

}  // namespace Boat05
