#pragma once
#include <BoatAcquisition.h>

namespace Boat04 {

enum class Source : uint8_t { Digital, Analog, Listener, Demo };

// One observation per completed sensor pair or accepted relative MWV.
// Both outputs can poll the same snapshot independently of acquisition.
class Wind {
 public:
  enum Reason : uint8_t {
    Startup = 0, Valid = 1, Failed = 2, Stale = 3, Range = 4,
    Calm = 5, Dispersed = 6, BadConfig = 7
  };
  enum Warning : uint8_t { FastTurn = 1, SpeedStep = 2, CheckVane = 4, CheckCups = 8 };

  void begin(Source source, uint16_t bow10, uint16_t tauMs, uint16_t gateCms);
  void accept(uint32_t now, const BoatWind::WindSample &sample);
  void fail();
  const BoatWind::WindSample &poll(uint32_t now);

  uint8_t sid() const { return pair_.valid ? sid_ : uint8_t(255); }
  uint32_t sequence() const { return sequence_; }  // Last published pair, starts at 0
  uint8_t warnings() const { return flags_; }
  uint8_t reason() const { return reason_; }
  Source source() const { return source_; }
  float strength() const { return strength_; }
  const BoatWind::WindSample &raw() const { return raw_; }  // Diagnostics only

 private:
  Source source_ = Source::Digital;
  uint16_t tauMs_ = 0, gateCms_ = 0;
  float offset_ = 0, limit_ = 0;
  BoatWind::WindSample raw_, pair_;
  uint32_t sequence_ = 0;
  uint8_t sid_ = 255, flags_ = 0;
  Reason reason_ = BadConfig;
  float x_ = 0, y_ = 0, strength_ = 0;
  uint32_t angleSince_ = 0, speedSince_ = 0;
  float startingSpeed_ = 0, startingAngle_ = 0;

  bool tracking() const { return reason_ == Valid || reason_ == Dispersed; }
  void reject(Reason why);
  void checkRates(const BoatWind::WindSample &sample, uint32_t dt, bool continuing);
};

}  // namespace Boat04
