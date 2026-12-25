#pragma once
#include <stddef.h>
#include <stdint.h>

namespace Boat05 {

struct NavData {
  // Only use a value while its corresponding flag is true.
  bool rmc = false, sog = false, cog = false;
  char utc[7] = {};  // RMC UTC, HHMMSS
  float knots = 0, courseDeg = 0;
  bool gga = false, altitude = false, depth = false;
  uint8_t fix = 0, sats = 0;
  float altitudeM = 0, depthM = 0;  // Depth below the transducer
  bool waypoint = false, vmg = false;
  float bearingDeg = 0, distanceNm = 0, vmgKnots = 0;
};

struct NavStats {
  uint32_t rmc = 0, gga = 0, depth = 0, invalid = 0, bad = 0;
};

// One receiver per physical 0183 input. No I/O, dynamic memory or cached tracks.
class Nav {
 public:
  // True only on the LF that completes a new active RMC.
  bool feed(char byte, uint32_t now);
  // Call every loop, including in silence. Each stream expires independently.
  const NavData &poll(uint32_t now);
  const NavStats &stats() const { return counts_; }

  // Optional local target, signed decimal degrees. Wait for the next RMC.
  bool setWaypoint(float latDeg, float lonDeg);
  void clearWaypoint();
  // Call on an RMC event for optional USB output. 48 bytes includes CRLF and NUL.
  bool vtg(uint32_t now, char *out, size_t size);

 private:
  void invalidateRmc();
  void project(float latDeg, float lonDeg);
  bool finish(uint32_t now);
  bool readRmc(char **fields, uint8_t count, uint32_t now);
  void readGga(char **fields, uint8_t count, uint32_t now);
  void readDepth(char **fields, uint8_t count, bool dbt, uint32_t now);
  NavData data_;
  NavStats counts_;
  uint32_t rmcAt_ = 0, ggaAt_ = 0, depthAt_ = 0;
  bool target_ = false;
  float targetLat_ = 0, targetLon_ = 0;
  char talker_[2] = {};
  char line_[80] = {};  // 82 bytes on wire including CRLF
  uint8_t used_ = 0;
  bool cr_ = false;
  uint32_t started_ = 0;
};

}  // namespace Boat05
