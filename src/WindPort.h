#pragma once
// Private to BoatWind.cpp. Keep USB Serial free for the bench console.
#include "BoatWind.h"
#if defined(ARDUINO_AVR_UNO)
#include <SoftwareSerial.h>
#elif !defined(__AVR_ATmega2560__)
#error "Select Arduino Uno R3 or Mega 2560, or add a verified UART mapping here."
#endif

namespace BoatWind {
namespace Port {

#if defined(ARDUINO_AVR_UNO)
static SoftwareSerial bus(2, 3);  // RX, TX
#else
static auto &bus = Serial1;      // Mega D19 RX1, D18 TX1
#endif
static Adapter config = {-1, true};

static void direction(bool transmit) {
  if (config.directionPin >= 0) {
    digitalWrite(config.directionPin, transmit == config.transmitHigh ? HIGH : LOW);
  }
}

static void begin(Adapter adapter) {
  config = adapter;
  if (config.directionPin >= 0) {
    direction(false);  // Preload the receive state before enabling the output.
    pinMode(config.directionPin, OUTPUT);
  }
  bus.begin(9600);  // 8N1
}

static bool send(const uint8_t *frame, size_t length) {
  delay(5);  // Modbus RTU silence, more than 3.5 characters at 9600 8N1.
  while (bus.available()) bus.read();
  direction(true);
  if (config.directionPin >= 0) delayMicroseconds(10);
  const size_t sent = bus.write(frame, length);
  bus.flush();  // Wait for the final stop bit. AVR SoftwareSerial writes synchronously.
  direction(false);
  return sent == length;
}

}  // namespace Port
}  // namespace BoatWind
