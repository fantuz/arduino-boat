// C++17 host harness. Exercise the actual sketch and its UART/ADC port.
// The clock is virtual. Time spent executing instructions is not measured.
#include <algorithm>
#include <iostream>
#include <iterator>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#ifdef _MSC_VER
#pragma warning(push)
// AVR C++11 selects profiles with constant conditions, before C++17 if constexpr.
#pragma warning(disable : 4127)
#endif
#include "../examples/WindBridge/WindBridge.ino"
#ifdef _MSC_VER
#pragma warning(pop)
#endif

namespace {
constexpr bool capture = Settings::USB == Settings::Usb::Capture;
constexpr bool analog = Settings::SOURCE == Settings::Source::Analog;
constexpr uint32_t start = UINT32_MAX - 60029;
const std::string incoming = "$WIMWV,65.5,R,7.2,N,A*10\r\n";

void resetBoard() {
  Serial = Serial1 = Serial2 = Serial3 = HardwareSerial{};
  UCSR3B = _BV(TXEN3);
  UCSR1A = UCSR1B = ADCSRA = 0;
  listener = BoatWind::NmeaInput{};
  txDrops = usbDrops = 0;
  model::now = start;
  setup();
  assert(ready && !model::led && !(UCSR3B & _BV(TXEN3)));
  assert(Serial.baud == 115200 && Serial3.baud == 4800);
  assert(Serial1.baud == (Settings::USE_SENSORS ? 9600u : 0u));
  assert(Serial2.baud == (Settings::TALK ? 4800u : 0u));
}

void advance(uint32_t ms) {
  model::now += ms;
  Serial.advance(ms);
  Serial1.advance(ms);
  Serial2.advance(ms);
  UCSR1A = Serial1.pending ? 0 : _BV(TXC1);
  ADCSRA &= ~_BV(ADSC);  // Complete the A0 conversion at the next service.
}

struct Modbus {
  uint32_t sentAt = 0;
  unsigned id = 0, index = 0;
  void receive(uint32_t ms) {
    // 8 bytes at 9600 baud rounded to 9 ms, 10 ms turnaround, 7 reply bytes.
    static const uint8_t vane[] = {2, 3, 2, 2, 0x8f, 0xbc, 0x80};
    static const uint8_t cups[] = {3, 3, 2, 0, 0x25, 0, 0x5f};
    while (id && index < 7 && ms - sentAt >= 19 + ((index + 1) * 10000 + 9599) / 9600)
      Serial1.inject((id == 2 ? vane : cups)[index++]);
  }
  void request(uint32_t ms) {
    if (Serial1.written.empty()) return;
    assert(Serial1.written.size() == 8 && Serial1.written[1] == 3);
    id = uint8_t(Serial1.written[0]);
    assert(id == 2 || (!analog && id == 3));
    Serial1.written.clear();
    sentAt = ms;
    index = 0;
    if (id == 2 && ms >= 60000 && ms < 70000) id = 0;    // Silent vane over wrap.
    if (id == 3 && ms >= 200000 && ms < 210000) id = 0;  // Silent digital cups.
  }
};

void stress(uint32_t period) {
  resetBoard();
  auto cfg = outputConfig;
  cfg.periodMs = period;
  assert(sender.begin(cfg, start, Settings::FIRST_DELAY_MS));
  constexpr uint32_t duration = 600000, step = 3;
  Modbus bus;
  uint32_t bytes = 0, maxAge = 0, normalCycle = 0;
  BoatWind::NmeaInput downstream;
  for (uint32_t ms = 0; ms <= duration; ms += step) {
    if (ms) advance(step);
    bus.receive(ms);
    while (bytes < ms * 480 / 1000) {
      Serial3.inject(uint8_t(incoming[bytes % incoming.size()]));
      ++bytes;
    }
    loop();
    bus.request(ms);
    assert(Serial3.rx.empty() && Serial3.written.empty());
    if (ms < 60000) normalCycle = acquisition.stats().maxCycleMs;
    if (Serial2.written.empty()) continue;
    assert(Serial2.written == Serial.written);
    assert(Serial2.written.size() <= 29);
    bool ok = false;
    for (char c : Serial2.written) ok = downstream.feed(c, millis());
    assert(ok && downstream.angleDeg() == 65.5f);
    assert(Serial2.written == (analog ? "$WIMWV,65.5,R,29.2,N,A*2C\r\n" : incoming));
    const auto sample = currentWind(millis());
    const uint32_t age = millis() - sample.stampMs;
    assert(sample.valid && age < cfg.maxAgeMs);
    maxAge = std::max(maxAge, age);
    if (Settings::USE_SENSORS) {
      assert(ms < 60500 || ms >= 70000);
      if (!analog) assert(ms < 200500 || ms >= 210000);
    }
    Serial2.written.clear();
    Serial.written.clear();
  }
  const auto &rx = listener.stats();
  assert(rx.apparent == bytes / incoming.size() && rx.badChecksum == 0 && !rx.overflow);
  assert(!usbDrops && !txDrops && !model::led);
  if (capture) {
    assert(Serial.written.size() == bytes && Serial2.written.empty());
    for (size_t i = 0; i < bytes; ++i) assert(Serial.written[i] == incoming[i % incoming.size()]);
    std::cout << "Passive capture " << bytes << " bytes identical\n";
    return;
  }
  const auto &o = sender.stats();
  const auto &s = acquisition.stats();
  assert(o.produced == downstream.stats().apparent);
  assert(o.produced + o.suppressed == duration / period);
  assert(o.maxLateMs < step && !o.missed && !s.missed);
  if (Settings::USE_SENSORS) {
    const uint32_t missing = analog ? 20 : 40;
    assert(s.timeouts == missing && s.good == 1200 - missing);
    assert(s.maxCycleMs < 500 && normalCycle < 125);
    // The first slot after each disconnect precedes the timeout.
    const uint32_t beforeTimeout = analog ? 1u : 2u;
    assert(o.suppressed == missing * 500 / period - beforeTimeout && acquisition.sample().valid);
  } else {
    assert(!o.suppressed && !s.cycles);
  }
  std::cout << (Settings::USE_SENSORS ? (analog ? "Analog" : "Digital") : "Relay")
            << " " << 1000 / period << " Hz | Rx " << rx.apparent
            << " | sent " << o.produced << " | silent " << o.suppressed
            << " | max late " << o.maxLateMs << " ms | max age " << maxAge
            << " ms | cycle normal/all " << normalCycle << "/" << s.maxCycleMs << " ms\n";
  // A full output queue must never receive a partial sentence.
  Serial2.pending = 620000;
  assert(!sendLine(Serial2, incoming.c_str()) && Serial2.written.empty());
}

void fixture(const std::string &data) {
  resetBoard();
  // Replay simulator --faults in 500 ms slots, with 3 seconds before line 8.
  unsigned line = 0;
  for (char c : data) {
    if (c == '$' && line == 7) {
      for (int i = 0; i < 3000; ++i) { advance(1); loop(); }
    }
    advance(3);
    Serial3.inject(uint8_t(c));
    loop();
    if (c == '\n') {
      ++line;
      if (line >= 5 && line <= 7) assert(!listener.fresh(millis(), 1500));
      if (line == 8) assert(listener.fresh(millis(), 1500));
      while ((millis() - start) % 500) { advance(1); loop(); }
    }
  }
  const auto &n = listener.stats();
  assert(line == 12 && n.apparent == 8 && n.badChecksum == 1 && n.invalid == 1);
  assert(n.theoretical == 1 && n.vpw == 1 && n.malformed == 0);
  assert(Serial3.written.empty() && !txDrops && !usbDrops);
  if (capture) {
    assert(Serial.written == data && Serial2.written.empty());
  } else {
    assert(!Serial.written.empty());
    if (Settings::TALK) assert(Serial2.written == Serial.written);
    else assert(Serial2.written.empty());
    assert(sender.stats().suppressed == 9);
    const auto count = sender.stats().produced;
    for (int i = 0; i < 3000; ++i) { advance(1); loop(); }
    assert(!listener.fresh(millis(), 1500) && sender.stats().produced == count + 2);
  }
  std::cout << "Simulator replay and fault checks passed\n";
}

[[maybe_unused]] void demo() {
  resetBoard();
  model::now = 0;
  setup();
  for (unsigned ms = 1; ms <= 20000; ++ms) {
    advance(1);
    loop();
  }
  assert(Serial1.written.empty() && Serial2.written.empty() && Serial3.written.empty());
  assert(Serial.written.find("$WIMWV,0.0,R,") != std::string::npos);
  assert(sender.stats().suppressed == 4 && sender.stats().produced == 36);
  std::cout << "USB demo, north crossing and expiry passed\n";
}

[[maybe_unused]] void diagnosticPages() {
  resetBoard();
  Modbus bus;
  for (uint32_t ms = 0; ms <= 10000; ms += 3) {
    if (ms) advance(3);
    bus.receive(ms);
    loop();
    bus.request(ms);
  }
  assert(Serial.written.find("loopUs=3000 ageMs=126 acqMiss=0") != std::string::npos);
  assert(Serial.written.find("txDrop=0") != std::string::npos);
  assert(Serial.written.find('$') == std::string::npos);
  assert(Serial2.written.find(incoming) == 0 && !txDrops && !usbDrops);
  std::cout << "Diagnostic pages and independent TX2 passed\n";
}
}  // namespace

int main() {
#ifdef _WIN32
  _setmode(_fileno(stdin), _O_BINARY);
#endif
  if constexpr (Settings::USB == Settings::Usb::Diagnostics) {
    diagnosticPages();
    return 0;
  }
  if constexpr (Settings::SOURCE == Settings::Source::Demo) {
    demo();
    return 0;
  }
  if (!Settings::USE_SENSORS) {
    std::string data(std::istreambuf_iterator<char>(std::cin), {});
    fixture(data);
    if constexpr (!Settings::TALK && !capture) return 0;
  }
  stress(500);
  if (!capture) {
    stress(1000);
    stress(250);
  }
}
