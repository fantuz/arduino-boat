#pragma once
// Minimal Mega hardware model for the unmodified WindBridge setup() and loop().
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <string>

constexpr int LOW = 0, HIGH = 1, OUTPUT = 1, LED_BUILTIN = 13;
constexpr int UDRIE1 = 5, TXC1 = 6, TXEN3 = 3, MUX5 = 3, REFS0 = 6;
constexpr int ADEN = 7, ADSC = 6, ADPS2 = 2, ADPS1 = 1, ADPS0 = 0;
constexpr int _BV(int bit) { return 1 << bit; }
inline int UCSR1B, UCSR1A, UCSR3B, ADCSRB, ADMUX, ADCSRA, ADC = 341;

namespace model {
inline uint32_t now;
inline int led;
}
inline uint32_t millis() { return model::now; }
inline uint32_t micros() { return model::now * 1000; }
inline void pinMode(int pin, int mode) { assert(pin == LED_BUILTIN && mode == OUTPUT); }
inline void digitalWrite(int pin, int value) {
  assert(pin == LED_BUILTIN);
  model::led = value;
}

class HardwareSerial {
 public:
  uint32_t baud = 0;
  std::deque<uint8_t> rx;
  std::string written;
  uint32_t pending = 0;  // Bits * 1000 left on the wire.
  void begin(uint32_t rate) { baud = rate; }
  void advance(uint32_t ms) {
    const uint32_t sent = baud * ms;
    pending = pending > sent ? pending - sent : 0;
  }
  int availableForWrite() const { return 63 - int((pending + 9999) / 10000); }
  size_t write(const uint8_t *bytes, size_t n) {
    assert(baud && int(n) <= availableForWrite());
    pending += uint32_t(n) * 10000;
    written.append(reinterpret_cast<const char *>(bytes), n);
    return n;
  }
  size_t write(uint8_t c) { return write(&c, 1); }
  int read() {
    if (rx.empty()) return -1;
    const int c = rx.front();
    rx.pop_front();
    return c;
  }
  void inject(uint8_t c) {
    assert(baud && rx.size() < 63);
    rx.push_back(c);
  }
};

inline HardwareSerial Serial, Serial1, Serial2, Serial3;
