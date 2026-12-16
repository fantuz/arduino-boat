#pragma once
#include <BoatAcquisition.h>
#include <BoatNmeaOutput.h>
#include "src/Wind.h"
#include "src/Settings.h"

#if !defined(__AVR_ATmega2560__)
#error "WindBridge04 requires an Arduino Mega 2560"
#endif

// Edit here or use compiler.cpp.extra_flags. Start disconnected in USB Demo.
#ifndef BW_SOURCE
#define BW_SOURCE Demo       // Demo, Digital, Analog, Listener
#endif
#ifndef BW_USB
#define BW_USB Sentences     // Sentences, Diagnostics, Capture (Listener only)
#endif
#ifndef BW_TX2
#define BW_TX2 0             // Dedicated external 0183 talker
#endif
#ifndef BW_EEPROM_BASE
#define BW_EEPROM_BASE -1    // Disabled. Reserve 64 bytes on the spare before enabling.
#endif
#ifndef BW_WATCHDOG
#define BW_WATCHDOG 0        // Requires qualified BW_RESET_HANDOFF, see the guide
#endif
#ifndef BW_CAN
#define BW_CAN 0             // MCP2515, additional libraries and identity required
#endif
#ifndef BW_SERVICE
#define BW_SERVICE 0         // 1 forces passive USB service on every boot
#endif
#ifndef BW_DE_PIN
#define BW_DE_PIN -1         // -1 automatic, 7 manual, check your adapter
#endif

namespace Profile {
enum class Usb { Sentences, Diagnostics, Capture };
constexpr Boat04::Source source = Boat04::Source::BW_SOURCE;
constexpr Usb usb = Usb::BW_USB;
constexpr bool demo = source == Boat04::Source::Demo;
constexpr bool listener = source == Boat04::Source::Listener;
constexpr bool analog = source == Boat04::Source::Analog;
constexpr bool sensors = analog || source == Boat04::Source::Digital;
constexpr bool capture = usb == Usb::Capture;
constexpr uint8_t servicePin = 22;  // Ground at reset for local USB configuration.
constexpr uint32_t inputBaud = 4800;
constexpr uint32_t outputBaud = 4800;
constexpr uint32_t maxAgeMs = 1500;
constexpr BoatWind::Adapter adapter = {BW_DE_PIN, true};

static_assert(!capture || listener, "Capture needs the isolated RX3 listener");
static_assert(!(capture || demo) || (!BW_TX2 && !BW_CAN),
              "Demo and Capture must never drive field outputs");
static_assert(BW_DE_PIN == -1 || BW_DE_PIN == 7, "Select automatic direction or manual D7");
static_assert(BW_EEPROM_BASE == -1 || (BW_EEPROM_BASE >= 0 && BW_EEPROM_BASE <= 4032),
              "Reserve two adjacent 32-byte slots within the Mega EEPROM");

inline Boat04::Settings defaults() {
  Boat04::Settings s;
  s.bow10 = 0;
  s.tauMs = listener ? 0 : 1000;
  s.gateCms = listener ? 0 : (analog ? 80 : 50);
  s.periodMs = 500;
  return s;
}

inline BoatWind::SensorConfig sensorConfig() {
  BoatWind::SensorConfig c;
  c.revision = BoatWind::Vane::V2;  // V1 for 16 sectors
  c.analogCups = analog;
  c.referenceVolts = 5.00f;        // Measure AVcc for the SEN0170 divider
  c.periodMs = 500;
  c.timeoutMs = 250;
  c.maxSkewMs = 200;
  return c;
}

inline BoatWind::OutputConfig output(const Boat04::Settings &s) {
  BoatWind::OutputConfig c;
  c.periodMs = s.periodMs;
  c.maxAgeMs = maxAgeMs;
  c.bowOffsetDeg = 0;  // Wind already applied the offset before filtering.
  c.talker = BoatWind::Talker::WI;
  c.units = BoatWind::WindUnits::Knots;
  c.invalid = BoatWind::InvalidPolicy::Silent;
  return c;
}
}  // namespace Profile
