#pragma once
// Small, device-free hardware surface for the Listener build of WindBridge05.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../../../examples/WindBridge05/Pins.h"

#define PC_IMPORT(name) __attribute__((import_module("panel"), import_name(name)))
extern "C" PC_IMPORT("usb") void usbText(const uint8_t *, size_t);
constexpr int LOW=0, HIGH=1, OUTPUT=1, INPUT_PULLUP=2, CHANGE=1, LED_BUILTIN=13;
constexpr int UDRIE2=5, TXC2=6, TXEN3=3, MUX5=3, REFS0=6;
constexpr int ADEN=7, ADSC=6, ADPS2=2, ADPS1=1, ADPS0=0;
constexpr int _BV(int bit) { return 1 << bit; }
inline int UCSR2B, UCSR2A, UCSR3B, ADCSRB, ADMUX, ADCSRA, ADC;

namespace pc {
inline uint32_t now = 0;
inline int a = HIGH, b = HIGH, button = HIGH;
inline void (*edge)();
}
inline uint32_t millis() { return pc::now; }
inline uint32_t micros() { return pc::now * 1000; }
inline void pinMode(int, int) {}
inline void digitalWrite(int, int) {}
inline int digitalRead(int pin) {
  if (pin == Pins05::encoderA) return pc::a;
  if (pin == Pins05::encoderB) return pc::b;
  return pin == Pins05::pageButton ? pc::button : HIGH;
}
inline int digitalPinToInterrupt(int pin) { return pin; }
inline void attachInterrupt(int, void (*fn)(), int) { pc::edge = fn; }
inline void noInterrupts() {}
inline void interrupts() {}

struct HardwareSerial {
  int incoming = -1;
  void begin(uint32_t) {}
  int availableForWrite() const { return 63; }
  int read() { int v = incoming; incoming = -1; return v; }
  size_t write(const uint8_t *s, size_t n);
  size_t write(uint8_t v) { return write(&v, 1); }
};
inline HardwareSerial Serial, Serial2, Serial3;

inline size_t HardwareSerial::write(const uint8_t *s, size_t n) {
  if (this == &Serial) usbText(s, n);  // Only the on-screen USB monitor.
  return n;
}
