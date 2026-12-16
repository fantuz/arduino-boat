#pragma once
#include "src/Watchdog.h"

#ifndef BW_WATCHDOG
#define BW_WATCHDOG 0
#endif

#if BW_WATCHDOG && defined(ARDUINO_ARCH_AVR)
#include <avr/io.h>
#include <avr/wdt.h>
#if !defined(__AVR_ATmega2560__)
#error "Qualify watchdog startup on a spare ATmega2560 first"
#endif
#if BW_RESET_HANDOFF != 1 && BW_RESET_HANDOFF != 2
#error "Set BW_RESET_HANDOFF to 1 for verified direct MCUSR or 2 for verified GPIOR0"
#endif

// Include this wrapper in the main sketch translation unit only. Firmware
// ahead of this hook must preserve the token and handle the short timeout.
namespace Boat04 {
static volatile RetryToken retained __attribute__((section(".noinit")));
static volatile uint8_t resetFlags __attribute__((section(".noinit")));
static void captureReset() __attribute__((used, naked, section(".init3")));
static void captureReset() {
#if BW_RESET_HANDOFF == 1
  resetFlags = MCUSR;
#else
  resetFlags = GPIOR0;
  GPIOR0 = 0;
#endif
  MCUSR = 0;
  wdt_disable();
}
}  // namespace Boat04
#endif

namespace Boat04 {
class Guard {
  Watchdog monitor;
 public:
#if !defined(ARDUINO_ARCH_AVR)
  RetryToken retained = {};
  uint8_t cause = 1;
  uint32_t feeds = 0;
#endif
  bool begin(uint32_t now, bool service, bool acquisition, bool mwv, bool can) {
#if BW_WATCHDOG
#if defined(ARDUINO_ARCH_AVR)
    const uint8_t cause = resetFlags;
#endif
    if (!monitor.begin(retained, cause, now, service, acquisition, mwv, can)) return false;
#if defined(ARDUINO_ARCH_AVR)
    wdt_enable(WDTO_2S);
#endif
#else
    (void)now;
    (void)acquisition;
    (void)mwv;
    (void)can;
#endif
    return !service;
  }
  void tick(uint32_t now, bool acquisitionHealthy, bool mwvHealthy, bool canHealthy) {
    if (!monitor.tick(now, acquisitionHealthy, mwvHealthy, canHealthy)) return;
#if BW_WATCHDOG && defined(ARDUINO_ARCH_AVR)
    wdt_reset();
#elif !defined(ARDUINO_ARCH_AVR)
    ++feeds;
#endif
  }
  bool active() const { return monitor.active(); }
  bool retry() const { return monitor.retry(); }
};
}  // namespace Boat04
