#pragma once
#include <BoatAcquisition.h>
#include <BoatNmeaOutput.h>

namespace Settings {
enum class Source { Digital, Analog, Listener, Demo };
enum class Usb { Diagnostics, Sentences, Capture };

// Change these two choices, or use -DBOAT_SOURCE=Listener -DBOAT_USB=Capture.
#ifndef BOAT_SOURCE
#define BOAT_SOURCE Digital
#endif
#ifndef BOAT_USB
#define BOAT_USB Sentences
#endif
constexpr Source SOURCE = Source::BOAT_SOURCE;
constexpr Usb USB = Usb::BOAT_USB;
constexpr bool USE_SENSORS = USB != Usb::Capture &&
    (SOURCE == Source::Digital || SOURCE == Source::Analog);

// Enable explicitly for a Listener-to-box relay only on a separate talker circuit.
// Demo data stays on USB. Capture is always passive.
#ifndef BOAT_RELAY
#define BOAT_RELAY 0
#endif
constexpr bool RELAY_LISTENER = BOAT_RELAY == 1;
constexpr bool TALK = USB != Usb::Capture &&
    (USE_SENSORS || (SOURCE == Source::Listener && RELAY_LISTENER));
constexpr uint32_t INPUT_BAUD = 4800;
constexpr uint32_t OUTPUT_BAUD = 4800;
// Put each output slot just after a typical sensor pair. 0 waits a full period.
constexpr uint16_t FIRST_DELAY_MS = USE_SENSORS ? 125 : 0;
constexpr BoatWind::Adapter ADAPTER = {-1, true};  // -1 automatic, or verified DE pin/polarity

inline BoatWind::SensorConfig sensors() {
  BoatWind::SensorConfig cfg;
  cfg.analogCups = SOURCE == Source::Analog;
  cfg.revision = BoatWind::Vane::V2;  // Use V1 for a 16-sector vane.
  cfg.periodMs = 500;                 // Independent from the output rate.
  cfg.timeoutMs = 250;
  cfg.maxSkewMs = 200;
  cfg.referenceVolts = 5.00f;         // Measured Mega rail for the 10k/20k divider.
  return cfg;
}

inline BoatWind::OutputConfig output() {
  BoatWind::OutputConfig cfg;
  cfg.periodMs = 500;               // 1000, 500 or 250 ms for 1, 2 or 4 Hz.
  cfg.maxAgeMs = 1500;
  cfg.bowOffsetDeg = 0;             // Clockwise reading with air flowing from ahead.
  cfg.talker = BoatWind::Talker::WI; // Or II
  cfg.units = BoatWind::WindUnits::Knots;  // Or MetersPerSecond
  cfg.invalid = BoatWind::InvalidPolicy::Silent;  // Or SendV
  return cfg;
}
}  // namespace Settings
