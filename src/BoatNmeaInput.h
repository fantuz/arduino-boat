#pragma once
#include <stdint.h>

namespace BoatWind {

struct InputStats {
  uint32_t apparent, theoretical;  // Valid MWV readings, by reference.
  uint32_t vpw, rmc, vtg, vhw, other;  // Frame counts only, no field decoding.
  uint32_t invalid, badChecksum, malformed, overflow;
};

// Passive NMEA 0183 receiver. Feed one physical listener per instance.
// No I/O, forwarding, background polling or dynamic memory.
class NmeaInput {
 public:
  // True only on the LF completing a new, valid relative MWV.
  bool feed(char byte, uint32_t nowMs);

  // Call regularly even in silence. Expiration latches until the next good
  // relative MWV so a stale reading cannot reappear when millis() wraps.
  bool fresh(uint32_t nowMs, uint32_t maxAgeMs) const;

  // Last good relative MWV. Use the values only while fresh() returns true.
  float angleDeg() const { return angle_; }
  float speedMps() const { return speed_; }
  uint32_t receivedMs() const { return received_; }
  const char *talker() const { return talker_; }
  const InputStats &stats() const { return stats_; }

 private:
  bool finish(uint32_t nowMs);
  bool decodeWind(uint32_t nowMs);

  char line_[80];  // 82 bytes on the wire, including the final CR LF.
  uint8_t used_ = 0;
  bool cr_ = false;
  uint32_t started_ = 0, received_ = 0;
  mutable bool valid_ = false;
  float angle_ = 0, speed_ = 0;
  char talker_[3] = {};
  InputStats stats_ = {};
};

}  // namespace BoatWind
