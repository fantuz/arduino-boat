#pragma once

#include <cassert>
#include <cstdint>
#include <cstring>
#include <deque>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

#define F(text) text
constexpr uint8_t LOW = 0, HIGH = 1, OUTPUT = 1, A0 = 14;

namespace mock {
using Frame = std::vector<uint8_t>;
inline std::deque<Frame> responses;
inline std::vector<Frame> requests;
inline uint32_t now = 0;
inline int adc = 341, rx = -1, tx = -1;
inline std::string trace;
}  // namespace mock

// Advance on every call so a sketch waiting for a timeout always makes progress.
inline uint32_t millis() { return mock::now++; }
inline void delay(uint32_t ms) { mock::now += ms; }
inline void delayMicroseconds(unsigned int) {}
inline int analogRead(uint8_t pin) { assert(pin == A0); return mock::adc; }
inline void pinMode(uint8_t pin, uint8_t mode) { assert(pin == 7 && mode == OUTPUT); }
inline void digitalWrite(uint8_t pin, uint8_t level) {
  assert(pin == 7);
  mock::trace += level ? 'H' : 'L';
}

class HardwareSerial {
 public:
  inline static HardwareSerial *bus = nullptr;
  unsigned long baud = 0;
  std::deque<uint8_t> input;
  std::ostringstream output;

  void begin(unsigned long rate) {
    baud = rate;
    if (rate == 9600) bus = this;
  }
  int available() const { return int(input.size()); }
  int read() {
    if (input.empty()) return -1;
    int b = input.front();
    input.pop_front();
    return b;
  }
  size_t write(const uint8_t *data, size_t count) {
    assert(bus == this);
    mock::trace += 'W';
    mock::requests.emplace_back(data, data + count);
    if (!mock::responses.empty()) {
      auto &frame = mock::responses.front();
      input.insert(input.end(), frame.begin(), frame.end());
      mock::responses.pop_front();
    }
    return count;
  }
  void flush() { if (this == bus) mock::trace += 'F'; }
  template <class T> void print(T v) { output << v; }
  void print(uint8_t v) { output << unsigned(v); }
  void print(float v, int digits) { output << std::fixed << std::setprecision(digits) << v; }
  template <class... Args> void println(Args... args) { print(args...); println(); }
  void println() { output << '\n'; }
};

inline HardwareSerial Serial;
#ifdef __AVR_ATmega2560__
inline HardwareSerial Serial1;
#endif
