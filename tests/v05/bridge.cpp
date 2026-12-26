// Exercise the complete sketch. No device is connected.
#include <iostream>
#include <fstream>
#include <cstring>
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4127)
#endif
#include "../../examples/WindBridge05/WindBridge05.ino"
#ifdef _MSC_VER
#pragma warning(pop)
#endif

namespace {
const std::string windLine = "$WIMWV,65.5,R,7.2,N,A*10\r\n";
const std::string rmc = "$GNRMC,120000.12,A,0000.000,N,00000.000,E,10.0,090.0,010101,,,A*79\r\n";
const std::string depth = "$SDDPT,3.7,-0.5,50.0*4C\r\n";
const std::string fix = "$GPGGA,120000,0000.000,N,00000.000,E,1,08,1.0,17.2,M,0.0,M,,*4C\r\n";

void boot(bool service = false) {
  Serial = Serial1 = Serial2 = Serial3 = HardwareSerial{};
  model::now = UINT32_MAX - 30000;
  model::driver = LOW;
  model::service = service;
  UCSR3B = _BV(TXEN3);
  UCSR2A = UCSR2B = ADCSRA = 0;
  // Start in the opposite ADC bank so either bank must be selected explicitly.
  ADCSRB = Pins05::cups < 62 ? _BV(MUX5) : 0;
  ADMUX = 0xff;
  store = Boat04::Store{};
  setup();
  assert(Serial.baud == 115200 && !Serial1.baud && Serial1.written.empty());
  if (running && !Profile::demo) assert(bool(UCSR3B & _BV(TXEN3)) == bool(BW_TX3));
}

void advance(uint32_t ms) {
  model::now += ms;
  Serial.advance(ms);
  Serial2.advance(ms);
  Serial3.advance(ms);
  UCSR2A = Serial2.pending ? 0 : _BV(TXC2);
  if (ADCSRA & _BV(ADSC)) {
    const int bank = ADCSRB & _BV(MUX5) ? 8 : 0;
    assert(Profile::analog && (ADMUX & ~7) == _BV(REFS0));
    assert(54 + bank + (ADMUX & 7) == Pins05::cups);
  }
  ADCSRA &= ~_BV(ADSC);
}

void run(uint32_t ms) {
  while (ms--) { advance(1); loop(); }
}

#if BW_PANEL
void inject(HardwareSerial &uart, const std::string &s) {
  for (char c : s) { uart.inject(uint8_t(c)); run(2); }
}

void injectNoise(HardwareSerial &uart, uint32_t count) {
  uint32_t state = 0x18a5c0deu;
  while (count--) {
    state = state * 1103515245u + 12345u;
    uint8_t byte = uint8_t(state >> 24);
    if (count % 991 == 0) byte = '$';
    else if (count % 983 == 0) byte = '\r';
    else if (count % 977 == 0) byte = '\n';
    uart.inject(byte);
    run(2);
  }
}

bool contains(int row, const char *str) {
  return model::rows[row].find(str) != std::string::npos;
}

void key() {
  model::key = LOW;
  run(48);
  model::key = HIGH;
  run(220);
}

void idlePanel() {
  assert(!model::started && !model::change && !Wire.begins && !model::paints);
}

// Each test binary selects exactly one of these four profiles in main().
[[maybe_unused]] void testPanel() {
  run(400);
  assert(contains(0,"APPARENT WIND") && contains(0,"DEMO") && contains(1,"LIVE"));
  assert(model::change && !model::masked);
  model::a = LOW;
  model::change();
  model::b = LOW;
  model::change();
  run(250);
  assert(knob.selected && (knob.track == 1 || knob.track == 359));
  assert(contains(8,"REF ") && contains(8,"DISPLAY ONLY"));
  key();
  assert(contains(0,"NAVIGATION") && contains(1,"--"));
  key();
  assert(contains(0,"MOTION") && contains(1,"--") && motionFaults > 0);
  key();
  assert(contains(0,"DIAGNOSTICS") && contains(4,"LOOP MAX"));
  key();
  assert(contains(0,"APPARENT WIND") && !Serial2.baud && !Serial3.baud);
}

void simulate() {
  const uint32_t navBad = navigator.stats().bad;
  const uint32_t windBad = listener.stats().badChecksum;
  std::ifstream file("panel.bin", std::ios::binary);
  assert(file);
  for (int i = 0; i < 60; ++i) {
    const int bytes = file.get();
    assert(bytes > 0 && bytes < 240);
    std::string slot(size_t(bytes), ' ');
    assert(file.read(&slot[0], bytes));
    inject(Serial3, slot);
    run(500 - 2*bytes);
    const auto &d = navigator.poll(millis());
    if (i == 20) assert(!d.depth && d.rmc && contains(7,"--"));
    if (i == 31) assert(d.depth && d.rmc && contains(2,"--") && contains(1,"STALE"));
    if (i == 43) assert(!d.rmc && d.gga && d.depth && contains(3,"7.2"));
    if (i == 59) assert(d.rmc && d.depth && d.gga && contains(5,"10.0"));
  }
  assert(navigator.stats().bad == navBad && listener.stats().badChecksum == windBad);
  std::cout << "Panel simulator: independent depth, wind and RMC gaps passed\n";
}

[[maybe_unused]] void testReceiver() {
  assert(Serial3.baud == 4800 && !Serial2.baud);
  if (Profile::capture) {
    idlePanel();
    inject(Serial3, rmc + "\r\n$BAD*FF\n" + windLine);
    run(2000);
    assert(Serial.written == rmc + "\r\n$BAD*FF\n" + windLine);
    assert(Serial3.written.empty());
    idlePanel();
    return;
  }
  inject(Serial3, rmc+depth+fix+windLine);
  run(350);
  assert(contains(2,"65.5") && contains(3,"7.2") && contains(7,"3.7"));
  assert(navigator.poll(millis()).fix == 1 && navigator.poll(millis()).sats == 8);
  assert(Serial3.written == (BW_TX3 ? windLine : ""));
  if (BW_USB_VTG) {
    assert(Serial.written == "$GNVTG,90.0,T,,M,10.0,N,18.5,K*4A\r\n" + windLine);
    assert(navigator.poll(millis()).waypoint);
  }
  key();
  assert(contains(1,"120000") && contains(2,"10.0") && contains(3,"90.0"));
  if (BW_USB_VTG) assert(contains(6,"60.0"));
  inject(Serial3, "$IIMWV,65.5,R,3.7,M,V*1B\r\n");
  assert(wind.reason() == Boat04::Wind::Failed && navigator.poll(millis()).rmc);
  run(3500);
  assert(!navigator.poll(millis()).depth && contains(1,"--") && contains(2,"--"));
  assert(Serial3.written.find("VTG") == std::string::npos);
  key(); key(); key();
  assert(contains(2,"--") && contains(3,"--"));
  inject(Serial3, windLine);
  run(400);
  assert(contains(2,"65.5"));
  const auto before = listener.stats();
  const auto navBefore = navigator.stats();
  injectNoise(Serial3, 50000);
  assert(listener.stats().apparent >= before.apparent &&
         listener.stats().malformed >= before.malformed &&
         navigator.stats().bad >= navBefore.bad);
  inject(Serial3, rmc + windLine);
  assert(wind.poll(millis()).valid && navigator.poll(millis()).rmc);
  if (BW_TX3) {
    Serial3.pending = 6000000;
    run(600);
    assert(txDrops > 0);
  } else simulate();
}

[[maybe_unused]] void testStorage() {
  idlePanel();
  assert(!running && !Serial2.baud && !Serial3.baud);
  boot(true);
  inject(Serial, "SET 0 1000 50 500\nSHOW\n");
  run(50);
  inject(Serial, "SAVE\n");
  run(200);
  assert(!running && Serial.written.find("VERIFIED") != std::string::npos);
  boot(true);
  uint8_t before[sizeof(storage.bytes)];
  std::memcpy(before, storage.bytes, sizeof(before));
  injectNoise(Serial, 50000);
  run(2100);
  assert(std::memcmp(before, storage.bytes, sizeof(before)) == 0);
  idlePanel();
  boot();
  assert(running && Serial3.baud && model::started == 1 && settings.tauMs == 1000);
}
[[maybe_unused]] void testSensors() {
  assert(Serial2.baud == 9600 && Serial3.baud == 4800);
  // Deliberately disagree with the digital and analog speed sources.
  const std::string stream = rmc + depth + fix + "$IIMWV,65.5,R,3.7,M,V*1B\r\n";
  const uint8_t vane[] = {2, 3, 2, 2, 0x8f, 0xbc, 0x80};
  const uint8_t cups[] = {3, 3, 2, 0, 0x25, 0, 0x5f};
  uint32_t sentAt = 0, bytes = 0, frames = 0;
  unsigned id = 0, index = 0;
  for (uint32_t ms = 0; ms <= 600000; ms += 3) {
    if (ms) advance(3);
    while (id && index < 7 && ms - sentAt >= 19 + ((index+1)*10000+9599)/9600) {
      assert(model::driver == LOW);
      Serial2.inject((id == 2 ? vane : cups)[index++]);
    }
    while (bytes < ms * 480 / 1000) {
      Serial3.inject(uint8_t(stream[bytes % stream.size()]));
      ++bytes;
    }
    loop();
    if (!Serial2.written.empty()) {
      assert(Serial2.written.size() == 8 && Serial2.written[1] == 3);
      id = uint8_t(Serial2.written[0]);
      assert(id == 2 || (!Profile::analog && id == 3));
      assert(model::driver == (Profile::adapter.directionPin >= 0 ? HIGH : LOW));
      Serial2.written.clear();
      sentAt = ms;
      index = 0;
      if (id == 2 && ms >= 25000 && ms < 35000) id = 0;
      if (id == 3 && ms >= 60000 && ms < 70000) id = 0;
    }
    if (!Serial3.written.empty()) {
      assert(BW_TX3 && (ms < 25500 || ms >= 35000));
      if constexpr (!Profile::analog) assert(ms < 60500 || ms >= 70000);
      assert(Serial3.written == (Profile::analog ? "$WIMWV,65.5,R,29.2,N,A*2C\r\n" : windLine));
      Serial3.written.clear();
      ++frames;
    }
  }
  assert(!usbDrops && !txDrops && !sender.stats().missed && !acquisition.stats().missed);
  assert(completed == (Profile::analog ? 1180u : 1160u));
  assert(frames == (BW_TX3 ? (Profile::analog ? 1181u : 1162u) : 0u));
  assert(sender.stats().maxLateMs <= 3);
  const auto &s = navigator.stats();
  assert(s.rmc >= bytes / stream.size() && s.depth >= bytes / stream.size() && s.gga >= bytes / stream.size());
  assert(s.bad == 0 && navigator.poll(millis()).rmc);
  assert(Serial.written.find("sog10=100 cog10=900 depth10=37 fix=1") != std::string::npos);
  assert(contains(2,"65.5") && contains(7,"3.7") && motionFaults > 250);
  std::cout << "10 min mixed RX at 4800 baud, rollover, lost replies: " << frames
            << " TX3 MWV, " << s.rmc << " RMC, max lateness " << sender.stats().maxLateMs << " ms\n";
  if constexpr (BW_WATCHDOG) {
    assert(guard.active() && guard.feeds > 5500);
    guard.cause = 8;
    boot();
    assert(running && guard.retry());
    boot();
    assert(!running && !Serial2.baud && !Serial3.baud);
  }
}
#endif
}  // namespace

int main() {
  boot();
#if BW_PANEL
  if constexpr (BW_EEPROM_BASE >= 0) testStorage();
  else if constexpr (Profile::listener) testReceiver();
  else if constexpr (Profile::sensors) testSensors();
  else testPanel();
#else
  run(20000);
  assert(Serial.written.find("imu=0") != std::string::npos && !Serial2.baud && !Serial3.baud);
#endif
}
