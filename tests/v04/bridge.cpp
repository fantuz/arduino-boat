// Exercise the actual Mega sketch using virtual serial ports and a synthetic clock.
#include <iostream>
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4127)  // AVR C++11 compile-time profiles.
#endif
#include "../../examples/WindBridge04/WindBridge04.ino"
#ifdef _MSC_VER
#pragma warning(pop)
#endif

namespace {
void boot(bool service = false) {
  Serial = Serial1 = Serial2 = Serial3 = HardwareSerial{};
  model::now = UINT32_MAX - 30000;
  model::driver = LOW;
  model::service = service;
  UCSR3B = _BV(TXEN3);
  UCSR1A = UCSR1B = ADCSRA = 0;
  listener = BoatWind::NmeaInput{};
  store = Boat04::Store{};
  setup();
  assert(Serial.baud == 115200 && !Serial3.written.size());
}

void advance(uint32_t step = 1) {
  model::now += step;
  Serial.advance(step);
  Serial1.advance(step);
  Serial2.advance(step);
  UCSR1A = Serial1.pending ? 0 : _BV(TXC1);
  ADCSRA &= ~_BV(ADSC);
}

void run(uint32_t ms) {
  while (ms--) { advance(); loop(); }
}

void inject(HardwareSerial &uart, const std::string &s) {
  for (char c : s) {
    uart.inject(uint8_t(c));
    run(2);
  }
}

void passive() {
  assert(!running && !Serial1.baud && !Serial2.baud && !Serial3.baud);
  assert(!guard.active() && !Serial1.written.size() && !Serial2.written.size());
}

[[maybe_unused]] void serviceTests() {
  constexpr int base = BW_EEPROM_BASE < 0 ? 0 : BW_EEPROM_BASE;
  boot();
  passive();
  assert(store.state() == Boat04::StoreState::Empty);
  inject(Serial, "SET 150 1000 50 500\nSAVE\n");
  run(200);
  assert(storage.bytes[base] == 255 && Serial.written.find("LOCKED") != std::string::npos);

  boot(true);
  passive();
  for (auto bad : {"SET 3600 0 0 500", "SET -1 1000 50 500", "SET 0 10001 50 500",
                   "SET 0 0 201 500", "SET 0 0 65537 500", "SET 0 1000 50 200",
                   "SET 0 1000 50 500x", "SET 0 1000 50 500 0"}) {
    inject(Serial, std::string(bad) + "\r\nSAVE\r\n");
    assert(!store.busy() && storage.bytes[base] == 255);
  }
  inject(Serial, "SET 150 1000 50 500\n");
  run(30001);
  Serial.written.clear();
  inject(Serial, "SHOW\nSAVE\n");
  assert(Serial.written.find("VALUES bow=0") != std::string::npos);
  assert(!store.busy() && storage.bytes[base] == 255);
  inject(Serial, "SET 150 1000 50 500\nSA");
  run(2001);
  inject(Serial, "VE\n");
  assert(!store.busy());
  inject(Serial, "SET 150 0 50 250\r\nSHOW\nSTATUS\nSAVE\n");
  run(200);
  passive();
  assert(store.state() == Boat04::StoreState::Saved && store.generation() == 0);
  assert(Serial.written.find("STAGED bow=150") != std::string::npos);
  assert(Serial.written.find("VERIFIED") != std::string::npos);
  Serial.written.clear();
  inject(Serial, "SHOW\n");
  assert(Serial.written.find("VALUES bow=150") != std::string::npos);
  assert(storage.bytes[base + 31] == 0xa5 && storage.bytes[base + 32] == 255);
  boot();
  assert(running && settings.bow10 == 150 && !settings.tauMs && settings.periodMs == 250);
  assert(!wind.poll(millis()).valid);
  inject(Serial3, "$WIMWV,65.5,R,7.2,N,A*10\r\n");
  run(250);
  assert(Serial2.written == "$WIMWV,65.5,R,7.2,N,A*10\r\n");  // Listener ignores bow offset.
  inject(Serial, "SET 50 1000 50 500\nSAVE\n");
  run(200);
  assert(store.generation() == 0 && storage.bytes[base + 32] == 255);
  storage.bytes[base + 12] ^= 1;
  boot();
  passive();
  assert(store.state() == Boat04::StoreState::Invalid);
  std::cout << "Service lock, provisioning, reboot and CRC recovery passed\n";
}

[[maybe_unused]] void listenerTests() {
  boot();
  assert(running && !Serial1.baud && !(UCSR3B & _BV(TXEN3)));
  assert(Serial3.baud == 4800 && Serial2.baud == (BW_TX2 ? 4800u : 0u));
  const std::string valid = "$WIMWV,65.5,R,7.2,N,A*10\r\n";
  const std::string bad = "$WIMWV,65.5,R,7.2,N,A*11\r\n";
  const std::string theoretical = "$IIMWV,65.5,T,3.7,M,A*0A\r\n";
  const std::string invalid = "$IIMWV,65.5,R,3.7,M,V*1B\r\n";
  inject(Serial3, valid + bad + theoretical);
  if constexpr (Profile::capture) {
    assert(Serial.written == valid + bad + theoretical);
    assert(!Serial2.baud && !Serial2.written.size() && !Serial3.written.size());
    std::cout << "Byte-preserving capture passed\n";
    return;
  }
  assert(wind.sid() == 0 && wind.sequence() == 0 && listener.stats().badChecksum == 1);
  run(400);
  assert(Serial.written == valid && Serial2.written == (BW_TX2 ? valid : ""));
  run(500);
  assert(wind.sid() == 0 && wind.sequence() == 0);  // Output did not re-ingest a sample.
  inject(Serial3, invalid);
  assert(wind.reason() == Boat04::Wind::Failed && wind.sid() == 255);
  run(600);
  assert(Serial.written == valid + valid);
  inject(Serial3, valid);
  assert(wind.sid() == 1 && wind.sequence() == 1);
  const auto stamp = wind.raw().stampMs;
  while (millis() - stamp < 1499) run(1);
  assert(wind.poll(millis()).valid);
  Serial3.inject('\n');  // Unrelated LF on the exact expiry boundary.
  run(1);
  assert(wind.reason() == Boat04::Wind::Stale && !wind.poll(millis()).valid);
  inject(Serial3, valid);
  assert(wind.sid() == 2 && Serial3.written.empty());
  if constexpr (BW_TX2) {
    const size_t before = Serial2.written.size();
    // Simulate sustained backpressure. A single fill drains before the slot.
    for (unsigned i = 0; i < 500; ++i) {
      Serial2.pending = 620000;
      run(1);
    }
    assert(txDrops == 1 && Serial2.written.size() == before);
    Serial2.pending = 0;
    run(500);
    assert(txDrops == 1 && Serial2.written.substr(before) == valid);
  }
  std::cout << "Listener validity, cadence, expiry and recovery passed\n";
}

[[maybe_unused]] void sensorTests() {
  boot();
  assert(running && Serial1.baud == 9600 && Serial2.baud == 4800);
  const std::string stream = "$WIMWV,65.5,R,7.2,N,A*10\r\n";
  const uint8_t vane[] = {2, 3, 2, 2, 0x8f, 0xbc, 0x80};
  const uint8_t cups[] = {3, 3, 2, 0, 0x25, 0, 0x5f};
  uint32_t sentAt = 0, bytes = 0;
  unsigned id = 0, index = 0, frames = 0;
  for (uint32_t ms = 0; ms <= 600000; ms += 3) {
    if (ms) advance(3);
    while (id && index < 7 && ms - sentAt >= 19 + ((index + 1) * 10000 + 9599) / 9600) {
      assert(model::driver == LOW);
      Serial1.inject((id == 2 ? vane : cups)[index++]);
    }
    while (bytes < ms * 480 / 1000) {
      Serial3.inject(uint8_t(stream[bytes % stream.size()]));
      ++bytes;
    }
    loop();
    if (!Serial1.written.empty()) {
      assert(Serial1.written.size() == 8 && Serial1.written[1] == 3);
      id = uint8_t(Serial1.written[0]);
      assert(id == 2 || (!Profile::analog && id == 3));
      if constexpr (BW_DE_PIN == 7) assert(model::driver == HIGH);
      Serial1.written.clear();
      sentAt = ms;
      index = 0;
      if (id == 2 && ms >= 25000 && ms < 35000) id = 0;
      if (id == 3 && ms >= 60000 && ms < 70000) id = 0;
    }
    if (!Serial2.written.empty()) {
      assert(ms < 25500 || ms >= 35000);
      if constexpr (!Profile::analog) assert(ms < 60500 || ms >= 70000);
      assert(Serial2.written == (Profile::analog ? "$WIMWV,65.5,R,29.2,N,A*2C\r\n" : stream));
      Serial2.written.clear();
      ++frames;
    }
  }
  assert(Serial3.written.empty() && listener.stats().apparent == 11076);
  assert(!usbDrops && !txDrops && !sender.stats().missed && !acquisition.stats().missed);
  assert(sender.stats().maxLateMs == 2 && completed == (Profile::analog ? 1180u : 1160u));
  assert(frames == (Profile::analog ? 1181u : 1162u));
  assert(wind.sequence() == completed - 1 && wind.sid() == (completed - 1) % 250);
  if constexpr (BW_WATCHDOG) {
    assert(guard.active() && guard.feeds > 5800);
    guard.cause = 8;
    boot();
    assert(running && guard.retry() && !wind.poll(millis()).valid);
    boot();
    passive();
  }
  std::cout << "10 min " << (Profile::analog ? "analog" : "digital")
            << " under full RX including faults and rollover: " << frames << " frames\n";
}
}  // namespace

int main() {
  if constexpr (BW_EEPROM_BASE >= 0) serviceTests();
  else if constexpr (Profile::listener) listenerTests();
  else if constexpr (Profile::sensors) sensorTests();
  else {
    boot();
    assert(running && !Serial1.baud && !Serial2.baud && !Serial3.baud);
    run(10001);
    assert(wind.reason() == Boat04::Wind::Calm);
    run(9500);
    assert(wind.reason() == Boat04::Wind::Stale && sender.stats().suppressed > 0);
    run(500);
    assert(wind.reason() == Boat04::Wind::Valid && !Serial.written.empty());
    std::cout << "USB demo and calm/stale intervals passed\n";
  }
}
