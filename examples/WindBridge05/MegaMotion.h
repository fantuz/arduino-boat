#pragma once
#include "src/Controls.h"

#if defined(__AVR_ATmega2560__)
#include <Wire.h>
#endif

#ifndef BW_IMU_AG
#define BW_IMU_AG 0x6B
#endif
#ifndef BW_IMU_M
#define BW_IMU_M 0x1E
#endif
static_assert(BW_IMU_AG == 0x6A || BW_IMU_AG == 0x6B, "Check LSM9DS1 SDO_A/G");
static_assert(BW_IMU_M == 0x1C || BW_IMU_M == 0x1E, "Check LSM9DS1 SDO_M");

namespace Boat05 {

// A tick runs at most one register operation. Wire itself is synchronous,
// with a finite timeout on each wait. No delays, scans or polling loops.
template<class Bus>
class MotionBus {
 public:
  explicit MotionBus(Bus &bus) : wire(bus) {}

  void begin() {
    wire.begin();
    wire.setWireTimeout(1500, true);
    phase = ProbeAG;
    active = false;
    failures = 0;
    sample = Attitude();
  }

  bool online() const { return active; }
  uint32_t faults() const { return failures; }
  const Attitude &value() const { return sample; }

  void tick(uint32_t now) {
    if (phase == Retry) {
      if (now - started < 2000) return;
      phase = ProbeAG;
    }
    if (active && now - lastFrame >= 500) return fail(now);
    if (phase == WaitData) {
      if (now - started < 100) return;
      started = now;
      phase = StatusAG;
    }
    if (active && now - started >= 80) return fail(now);

    // Register layout per ST LSM9DS1 DocID025715 Rev 3, sections 6-8.
    // Only configure the parts after checking BOTH identities.
    uint8_t v = 0;
    bool ok = false;
    wire.clearWireTimeoutFlag();
    switch (phase) {
      case ProbeAG: ok = read(BW_IMU_AG, 0x0F, &v, 1) && v == 0x68; break;
      case ProbeM:  ok = read(BW_IMU_M, 0x0F, &v, 1) && v == 0x3D; break;
      case BlockAG: ok = write(BW_IMU_AG, 0x22, 0x44); break;  // BDU, increment
      case RateGyro: ok = write(BW_IMU_AG, 0x10, 0x40); break; // 245 dps
      case RateAccel: ok = write(BW_IMU_AG, 0x20, 0x40); break; // 2 g
      case RateM: ok = write(BW_IMU_M, 0x20, 0x74); break; // 20 Hz, XY ultra
      case ScaleM: ok = write(BW_IMU_M, 0x21, 0); break; // 4 gauss
      case ZMode: ok = write(BW_IMU_M, 0x23, 0x0C); break; // Z ultra
      case BlockM: ok = write(BW_IMU_M, 0x24, 0x40); break;
      case StartM:
        if (!write(BW_IMU_M, 0x22, 0)) return fail(now); // Continuous
        started = lastFrame = now;
        prime = true;
        active = true;
        phase = WaitData;
        return;
      case StatusAG:
        if (!read(BW_IMU_AG, 0x17, &v, 1)) return fail(now);
        if ((v & 3) != 3) { phase = WaitData; return; }
        ok = true;
        break;
      case StatusM:
        if (!read(BW_IMU_M, 0x27, &v, 1)) return fail(now);
        if (!(v & 8)) { phase = WaitData; return; }
        ok = true;
        break;
      case Accel: ok = axes(BW_IMU_AG, 0x28, accel); break;
      case Gyro: ok = axes(BW_IMU_AG, 0x18, gyro); break;
      case Magnet:
        // Only the magnetometer uses the high bit to increment addresses.
        if (!axes(BW_IMU_M, 0xA8, mag)) return fail(now);
        // Discard the first conversion in case a previous boot left BDU set.
        if (!prime) sample = estimate(started, accel, gyro, mag);
        prime = false;
        lastFrame = started;
        phase = WaitData;
        return;
      default: return fail(now);
    }
    if (!ok) return fail(now);
    phase = Phase(phase + 1);
  }

 private:
  enum Phase : uint8_t {
    ProbeAG, ProbeM, BlockAG, RateGyro, RateAccel, RateM, ScaleM, ZMode, BlockM,
    StartM, WaitData, StatusAG, StatusM, Accel, Gyro, Magnet, Retry
  };
  Bus &wire;
  Phase phase = ProbeAG;
  uint32_t failures = 0, started = 0, lastFrame = 0;
  bool active = false, prime = true;
  Attitude sample;
  MotionAxes accel{}, gyro{}, mag{};

  void fail(uint32_t now) {
    phase = Retry;
    started = now;
    ++failures;
    active = false;
    sample = Attitude();
  }

  bool write(uint8_t address, uint8_t reg, uint8_t value) {
    wire.beginTransmission(address);
    wire.write(reg);
    wire.write(value);
    return wire.endTransmission() == 0 && !wire.getWireTimeoutFlag();
  }

  bool read(uint8_t address, uint8_t reg, uint8_t *out, uint8_t count) {
    wire.beginTransmission(address);
    wire.write(reg);
    if (wire.endTransmission(false) || wire.getWireTimeoutFlag()) return false;
    if (wire.requestFrom(address, count) != count || wire.getWireTimeoutFlag()) return false;
    for (uint8_t i = 0; i < count; ++i) {
      const int byteRead = wire.read();
      if (byteRead < 0) return false;
      out[i] = uint8_t(byteRead);
    }
    return true;
  }

  static int16_t little(const uint8_t *p) {
    return int16_t(uint16_t(p[0]) | (uint16_t(p[1]) << 8));
  }

  bool axes(uint8_t address, uint8_t reg, MotionAxes &v) {
    uint8_t bytes[6];
    if (!read(address, reg, bytes, 6)) return false;
    v.x = little(bytes);
    v.y = little(bytes + 2);
    v.z = little(bytes + 4);
    return true;
  }
};

#if defined(__AVR_ATmega2560__)
class MegaMotion : public MotionBus<TwoWire> {
 public:
  MegaMotion() : MotionBus<TwoWire>(Wire) {}
};
#endif

}  // namespace Boat05
