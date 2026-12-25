#pragma once
#include <stdint.h>

// WindBridge05 wiring source. Keep one decimal Mega digital pin per line
// so the wiring renderer can read the same assignments as the sketch.
namespace Pins05 {
constexpr uint8_t encoderA = 19;
constexpr uint8_t encoderB = 18;
constexpr uint8_t pageButton = 2;
constexpr uint8_t manualDE = 7;
// Analog header A0..A15 uses digital aliases 54..69, including for the ADC.
constexpr uint8_t service = 69;
constexpr uint8_t cups = 54;
constexpr uint8_t lcdRS = 38;
constexpr uint8_t lcdWR = 39;
constexpr uint8_t lcdCS = 40;
constexpr uint8_t lcdReset = 41;
constexpr uint8_t canCS = 53;

// Reserve all buses even when a particular build leaves them idle. Check the
// actual shield separately for other connections such as touch or SD.
// D0/D1 USB UART, D13 status LED, D14/D15 Serial3, D16/D17 Serial2,
// D20/D21 Wire, D22..D37 UTFT data, D50..D52 SPI, D53 hardware SS.
constexpr bool available(uint8_t pin) {
  return (pin >= 2 && pin <= 12) || pin == 18 || pin == 19 ||
         (pin >= 38 && pin <= 49);
}
constexpr bool interruptPin(uint8_t pin) {
  return pin == 2 || pin == 3 || pin == 18 || pin == 19;
}
static_assert(interruptPin(encoderA) && interruptPin(encoderB),
              "Encoder phases need free external interrupts on D2, D3, D18 or D19");
static_assert(available(pageButton) && available(manualDE) && available(lcdRS) &&
              available(lcdWR) && available(lcdCS) && available(lcdReset) &&
              (canCS == 53 || available(canCS)), "Reserved or invalid Mega digital pin");
static_assert(service >= 54 && service <= 69 && cups >= 54 && cups <= 69,
              "Service and analog cups require Mega analog header pins 54..69");

// Compare each assignment with its predecessors at compile time (C++11).
constexpr uint8_t assigned[] = {encoderA, encoderB, pageButton, manualDE, service,
                                cups, lcdRS, lcdWR, lcdCS, lcdReset, canCS};
constexpr bool unique(uint8_t i, uint8_t j) {
  return i == sizeof(assigned) ? true :
         j == i ? unique(i + 1, 0) :
         assigned[i] != assigned[j] && unique(i, j + 1);
}
static_assert(unique(1, 0), "WindBridge05 pin collision in Pins.h");
}  // namespace Pins05
