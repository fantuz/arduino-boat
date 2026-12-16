#pragma once
#include <stdint.h>

namespace Boat04 {

// Keep this trivial. The AVR wrapper places it in uninitialized SRAM.
struct RetryToken {
  uint16_t signature;
  uint8_t value;
  uint8_t inverse;
};

class Watchdog {
 public:
  // Exactly one ATmega2560 MCUSR flag must be present. A cold start
  // replenishes the single retry. A warm start must preserve the token.
  bool begin(volatile RetryToken &token, uint8_t cause, uint32_t now, bool service,
             bool acquisition, bool mwv, bool can);
  // Returns true only when the main loop may feed the hardware watchdog.
  bool tick(uint32_t now, bool acquisitionHealthy, bool mwvHealthy, bool canHealthy);
  bool active() const { return armed; }
  bool retry() const { return spent; }

 private:
  bool armed = false, spent = false;
  uint8_t required = 0;
  uint32_t lastWindow = 0;
};

}  // namespace Boat04
