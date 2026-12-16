#pragma once

#include "BoatTypes.h"

namespace BoatWind {

// Implement these operations without waiting for the peripheral. startTx must
// queue the whole request before returning true. txDone includes the stop bit.
class SensorPort {
 public:
  virtual int readByte() = 0;           // -1 if empty
  virtual bool startTx(const uint8_t *data, uint8_t len) = 0;
  virtual bool txDone() = 0;
  virtual void releaseTx() = 0;
  virtual void startAdc() = 0;
  virtual int adcResult() = 0;          // -1 while converting
};

struct SensorConfig {
  bool analogCups = false;
  Vane revision = Vane::V2;
  uint16_t periodMs = 500;
  uint16_t timeoutMs = 250;
  uint16_t maxSkewMs = 200;
  float referenceVolts = 5.0f;
};

struct WindSample {
  uint32_t stampMs = 0;                // Start of oldest request in the pair
  float degrees = 0;
  float mps = 0;
  bool valid = false;
};

struct SensorStats {
  uint32_t cycles = 0, good = 0, missed = 0;
  uint32_t timeouts = 0, crcErrors = 0, badFrames = 0;
  uint32_t outOfRange = 0, skewErrors = 0, portErrors = 0;
  uint32_t maxCycleMs = 0, maxSkewMs = 0;
};

// Fixed ID 2 for the vane and ID 3 for digital cups. Read-only FC03.
class Acquisition {
 public:
  bool begin(const SensorConfig &cfg, uint32_t now);
  void tick(SensorPort &port, uint32_t now);
  const WindSample &sample() const { return wind; }
  const SensorStats &stats() const { return counts; }

 private:
  enum class Phase { Off, Idle, Quiet, Sending, Receiving, Adc };
  Phase phase = Phase::Off;
  SensorConfig config;
  WindSample wind;
  SensorStats counts;
  uint32_t nextMs = 0, started = 0, entered = 0, lastByte = 0, vaneMs = 0;
  float angle = 0;
  uint8_t request[8] = {}, reply[8] = {}, used = 0;
  bool readingVane = true;
  void fail(uint32_t now, uint32_t &counter);
  void finish(uint32_t now);
  void accept(SensorPort &port, uint32_t now);
  void pair(const Reading &speed, uint32_t now, uint32_t speedMs);
};

}  // namespace BoatWind
