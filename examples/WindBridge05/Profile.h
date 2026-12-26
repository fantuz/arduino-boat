#pragma once
#include <BoatAcquisition.h>
#include <BoatNmeaOutput.h>
#include "Pins.h"
#include "src/Wind.h"
#include "src/Settings.h"

#if !defined(__AVR_ATmega2560__)
#error "WindBridge05 requires an Arduino Mega 2560"
#endif

// Edit here or use compiler.cpp.extra_flags. Start disconnected in USB Demo.
#ifndef BW_PANEL
#define BW_PANEL 0           // 1 enables the recovered display, knob/button and motion
#endif
#ifndef BW_DISPLAY
#define BW_DISPLAY BW_PANEL  // UTFT CTE32HR, 16-bit Mega shield
#endif
#ifndef BW_CONTROLS
#define BW_CONTROLS BW_PANEL // Encoder and button per Pins.h, common GND
#endif
#ifndef BW_MOTION
#define BW_MOTION BW_PANEL   // LSM9DS1 behind a verified I2C level translator
#endif
#ifndef BW_SERVICE_PIN
#define BW_SERVICE_PIN 0     // Sample Pins05::service at power-up if enabled.
#endif
#ifndef BW_SPI_CLEAR
#define BW_SPI_CLEAR 0       // Confirm the shield leaves D50-D53 free before CAN
#endif
#ifndef BW_USB_VTG
#define BW_USB_VTG 0         // Sentences mode only, add derived VTG to USB on valid RMC
#endif
#ifdef BW_TX2
#error "Remove BW_TX2. Serial2 now belongs to the sensors. Review the D14 talker wiring."
#endif
#if defined(BW_WP_LAT) != defined(BW_WP_LON)
#error "Define both BW_WP_LAT and BW_WP_LON locally, or leave both unset"
#endif
#ifndef BW_SOURCE
#define BW_SOURCE Demo       // Demo, Digital, Analog, Listener
#endif
#ifndef BW_USB
#define BW_USB Diagnostics   // Diagnostics, Sentences, Capture (Listener only)
#endif
#ifndef BW_TX3
#define BW_TX3 0             // D14 sends MWV via an isolated talker. D15 remains RX3.
#endif
#ifndef BW_EEPROM_BASE
#define BW_EEPROM_BASE -1    // Disabled. Reserve 64 bytes on the spare before enabling.
#endif
#ifndef BW_WATCHDOG
#define BW_WATCHDOG 0        // Requires qualified BW_RESET_HANDOFF, see the guide
#endif
#ifndef BW_TEST_WATCHDOG_STALL
#define BW_TEST_WATCHDOG_STALL 0 // Bench-only Demo stall; never use in an operating build
#endif
#ifndef BW_CAN
#define BW_CAN 0             // MCP2515, additional libraries and identity required
#endif
#if BW_CAN && !BW_SPI_CLEAR
#error "Verify shield pins and set BW_SPI_CLEAR=1 before using the CAN controller"
#endif
#ifndef BW_SERVICE
#define BW_SERVICE 0         // 1 forces passive USB service on every boot
#endif
#ifndef BW_DE_PIN
#define BW_DE_PIN -1         // -1 automatic, Pins05::manualDE for a verified manual adapter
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
constexpr uint8_t servicePin = Pins05::service;
constexpr uint32_t inputBaud = 4800;
constexpr uint32_t maxAgeMs = 1500;
constexpr BoatWind::Adapter adapter = {BW_DE_PIN, true};
constexpr bool validDirectionPin(int pin) {
  return pin == -1 || pin == Pins05::manualDE;
}

static_assert(!capture || listener, "Capture needs the isolated RX3 listener");
static_assert(!BW_USB_VTG || (usb == Usb::Sentences && !demo),
              "VTG requires a real navigation input and USB Sentences");
static_assert(!(capture || demo) || (!BW_TX3 && !BW_CAN),
              "Demo and Capture must never drive field outputs");
static_assert(!BW_TEST_WATCHDOG_STALL ||
              (BW_WATCHDOG && demo && usb == Usb::Diagnostics && !BW_PANEL && !BW_DISPLAY &&
               !BW_CONTROLS && !BW_MOTION && BW_EEPROM_BASE == -1 && !BW_TX3 && !BW_CAN &&
               !BW_SERVICE && !BW_SERVICE_PIN),
              "Watchdog stall probe requires bare USB Diagnostics Demo with storage, panel, service and field outputs off");
static_assert(validDirectionPin(BW_DE_PIN),
              "Select automatic direction or Pins05::manualDE");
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
