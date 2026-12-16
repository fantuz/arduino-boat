#include "BoatAcquisition.h"
#include "WindProtocol.h"
#include <string.h>

namespace BoatWind {

bool Acquisition::begin(const SensorConfig &cfg, uint32_t now) {
  phase = Phase::Off;
  counts = SensorStats();
  wind = WindSample();
  if (cfg.periodMs < 100 || cfg.timeoutMs < 15 || !cfg.maxSkewMs ||
      (cfg.revision != Vane::V1 && cfg.revision != Vane::V2) ||
      (cfg.analogCups && !(cfg.referenceVolts >= 4 && cfg.referenceVolts <= 5.5f))) {
    return false;
  }
  config = cfg;
  nextMs = now;
  phase = Phase::Idle;
  return true;
}

void Acquisition::finish(uint32_t now) {
  const uint32_t duration = now - started;
  if (duration > counts.maxCycleMs) counts.maxCycleMs = duration;
  phase = Phase::Idle;
}

void Acquisition::fail(uint32_t now, uint32_t &counter) {
  ++counter;
  wind.valid = false;  // Invalidate both channels. Never retry or reuse half a pair.
  finish(now);
}

void Acquisition::pair(const Reading &speed, uint32_t now, uint32_t speedMs) {
  if (speed.error) return fail(now, counts.outOfRange);
  const uint32_t skew = speedMs - vaneMs;
  if (skew > counts.maxSkewMs) counts.maxSkewMs = skew;
  if (skew > config.maxSkewMs) return fail(now, counts.skewErrors);
  wind.degrees = angle;
  wind.mps = speed.value;
  wind.stampMs = started;
  wind.valid = true;
  ++counts.good;
  finish(now);
}

void Acquisition::accept(SensorPort &port, uint32_t now) {
  if (used != 7 || reply[0] != request[0] || reply[1] != 3 || reply[2] != 2)
    return fail(now, counts.badFrames);
  if (crc16(reply, used) != 0) return fail(now, counts.crcErrors);
  const uint16_t raw = (uint16_t(reply[3]) << 8) | reply[4];
  if (!readingVane) return pair(decodeSpeed(raw), now, lastByte);

  const Reading v = decodeVane(raw, config.revision);
  if (v.error) return fail(now, counts.outOfRange);
  angle = v.value;
  vaneMs = lastByte;
  readingVane = false;
  entered = now;
  if (config.analogCups) {
    port.startAdc();
    phase = Phase::Adc;
  } else {
    phase = Phase::Quiet;  // lastByte already includes the gap after the vane reply
  }
}

void Acquisition::tick(SensorPort &port, uint32_t now) {
  switch (phase) {
    case Phase::Off: return;
    case Phase::Idle: {
      const uint32_t late = now - nextMs;
      if (late >= 0x80000000UL) return;
      const uint32_t skipped = late / config.periodMs;
      counts.missed += skipped;
      nextMs += (skipped + 1) * config.periodMs;
      ++counts.cycles;
      started = entered = lastByte = now;
      readingVane = true;
      phase = Phase::Quiet;
      return;
    }
    case Phase::Quiet: {
      // Drain a bounded amount of late/noisy traffic. A busy line also expires.
      if (now - entered >= config.timeoutMs) return fail(now, counts.portErrors);
      for (uint8_t i = 0; i < 16 && port.readByte() >= 0; ++i) lastByte = now;
      if (now - lastByte < 5) return;
      request[0] = readingVane ? 2 : 3;
      request[1] = 3;
      request[2] = request[3] = request[4] = 0;
      request[5] = 1;
      const uint16_t crc = crc16(request, 6);
      request[6] = uint8_t(crc);
      request[7] = uint8_t(crc >> 8);
      if (!port.startTx(request, sizeof(request))) return;
      entered = now;
      phase = Phase::Sending;
      return;
    }
    case Phase::Sending:
      if (!port.txDone()) {
        if (now - entered < 50) return;
        port.releaseTx();
        return fail(now, counts.portErrors);
      }
      port.releaseTx();
      used = 0;
      entered = now;
      phase = Phase::Receiving;
      return;
    case Phase::Receiving: {
      if (now - entered >= config.timeoutMs) return fail(now, counts.timeouts);
      for (uint8_t i = 0; i < 16; ++i) {
        const int b = port.readByte();
        if (b < 0) break;
        lastByte = now;
        reply[used++] = uint8_t(b);
        if (used == sizeof(reply)) {
          if (memcmp(reply, request, sizeof(request))) return fail(now, counts.badFrames);
          used = 0;  // An exact local echo, still waiting for the RTU response.
        }
      }
      if (used && now - lastByte >= 5) accept(port, now);
      return;
    }
    case Phase::Adc: {
      const int raw = port.adcResult();
      if (raw >= 0) return pair(decodeAnalog(uint16_t(raw), config.referenceVolts), now, now);
      if (now - entered >= 10) fail(now, counts.portErrors);
      return;
    }
  }
}

}  // namespace BoatWind
