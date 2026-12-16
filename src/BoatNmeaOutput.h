#pragma once
#include <stdint.h>

namespace BoatWind {

enum class Talker : uint8_t { WI, II };
enum class WindUnits : uint8_t { Knots, MetersPerSecond };
enum class InvalidPolicy : uint8_t { Silent, SendV };

struct OutputConfig {
  uint32_t periodMs = 1000;  // Minimum 100 ms for this low-speed output profile.
  uint32_t maxAgeMs = 1500;  // At this age a sample is already stale.
  float bowOffsetDeg = 0;    // Sensor angle with wind from ahead, subtracted.
  Talker talker = Talker::WI;
  WindUnits units = WindUnits::Knots;
  InvalidPolicy invalid = InvalidPolicy::Silent;
};

struct OutputStats {
  uint32_t produced;   // Formatted lines, including V. Transport may still drop them.
  uint32_t invalid;    // V lines.
  uint32_t suppressed; // Invalid or stale samples silenced by policy.
  uint32_t missed;     // Older slots skipped on late polls.
  uint32_t maxLateMs;  // Worst delay from the first outstanding deadline.
};

class NmeaOutput {
 public:
  // Starts a fresh schedule. A bad configuration disables output.
  bool begin(const OutputConfig &config, uint32_t now, uint32_t firstDelayMs = 0);

  // Call often. First deadline after firstDelayMs (0 = one period). Pass the
  // measurement time, not the time of the most recent transmission.
  // Returns at most one MWV line including CRLF, or nullptr. Consume the
  // internal buffer before the next poll. Never blocks on a serial port.
  const char *poll(uint32_t now, uint32_t sampleMs, bool valid,
                   float degrees, float metersPerSecond);
  const OutputStats &stats() const { return stats_; }

 private:
  OutputConfig config_;
  OutputStats stats_ = {};
  uint32_t lastSlot_ = 0;
  bool enabled_ = false;
  char line_[32];  // Maximum 29 bytes on the wire, plus NUL.
};

}  // namespace BoatWind
