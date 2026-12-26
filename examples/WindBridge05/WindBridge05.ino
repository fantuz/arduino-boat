// WindBridge v0.5 development sketch. Mega 2560. See Pins.h and Profile.h before wiring.
#include <Arduino.h>
#include <BoatAcquisition.h>
#include <BoatNmeaInput.h>
#include <BoatNmeaOutput.h>
#include "Profile.h"
#include "MegaSensors.h"
#include "AvrStorage.h"
#include "Service.h"
#include "Guard.h"
#include "Gateway.h"
#include "Panel.h"
#if BW_MOTION
#include "MegaMotion.h"
Boat05::MegaMotion motion;
#endif
#if BW_DISPLAY
Boat05::Panel panel;
#endif
Boat05::Nav navigator;
Boat05::Knob knob;
Boat05::Attitude attitude;
uint32_t motionFaults = 0;
#if BW_CONTROLS
Boat05::Encoder encoder;
Boat05::Button pageButton;
void turn() {
  encoder.edge(digitalRead(Pins05::encoderA), digitalRead(Pins05::encoderB));
}
#endif

Boat04::AvrStorage storage;
Boat04::Store store;
Boat04::Settings settings;
Service console;
Boat04::Guard guard;
MegaSensors link485;
BoatWind::Acquisition acquisition;
BoatWind::NmeaInput listener;
Boat04::Wind wind;
BoatWind::NmeaOutput sender;
BridgeGateway gateway;

bool running = false;
uint32_t txDrops = 0, usbDrops = 0, lateLoopsUs = 0;
uint32_t previousUs = 0, sensorProgress = 0, outputProgress = 0;
uint32_t completed = 0, failures = 0, slots = 0;
uint32_t demoAt = 0, reportAt = 0;
uint8_t demoStep = 0, page = 0;

void setup() {
  Serial.begin(115200);
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, HIGH);
  if (BW_SERVICE_PIN) pinMode(Profile::servicePin, INPUT_PULLUP);
  const bool local = BW_SERVICE || (BW_SERVICE_PIN && digitalRead(Profile::servicePin) == LOW);

  settings = Profile::defaults();
  bool configured = BW_EEPROM_BASE == -1;
  if (!configured && store.begin(storage, BW_EEPROM_BASE))
    configured = store.load(settings);
  configured = configured && Boat04::valid(settings);
  uint32_t now = millis();
  if (Profile::sensors)
    configured = configured && acquisition.begin(Profile::sensorConfig(), now);
  configured = configured && sender.begin(Profile::output(settings), now, Profile::sensors ? 125 : 0);

  // No field UART, ADC or CAN initialization in passive recovery or service.
  running = guard.begin(now, local || !configured, !Profile::capture,
                        !Profile::capture, BW_CAN != 0);
  if (!running) {
    console.begin(local, settings);
    return;
  }
  // Defer even the UTFT constructor until after passive/recovery decisions.
  if (!Profile::capture) {
#if BW_DISPLAY
    panel.begin();
#endif
#if BW_CONTROLS
    pinMode(Pins05::encoderA, INPUT_PULLUP);
    pinMode(Pins05::encoderB, INPUT_PULLUP);
    pinMode(Pins05::pageButton, INPUT_PULLUP);
    encoder.begin(digitalRead(Pins05::encoderA), digitalRead(Pins05::encoderB));
    attachInterrupt(digitalPinToInterrupt(Pins05::encoderA), turn, CHANGE);
    attachInterrupt(digitalPinToInterrupt(Pins05::encoderB), turn, CHANGE);
#endif
#if BW_MOTION
    motion.begin();
#endif
#if defined(BW_WP_LAT) && defined(BW_WP_LON)
    navigator.setWaypoint(BW_WP_LAT, BW_WP_LON);
#endif
  }
  if (BW_CAN) gateway.begin(millis());
  // Rebase the validated schedules after display and controller startup delays.
  now = millis();
  if (Profile::sensors) acquisition.begin(Profile::sensorConfig(), now);
  sender.begin(Profile::output(settings), now, Profile::sensors ? 125 : 0);
  wind.begin(Profile::source, settings.bow10, settings.tauMs, settings.gateCms);
  if (Profile::listener || Profile::sensors) {
    Serial3.begin(Profile::inputBaud);
    if (!BW_TX3) UCSR3B &= ~_BV(TXEN3);
  }
  if (Profile::sensors) link485.begin();

  completed = failures = slots = txDrops = usbDrops = lateLoopsUs = 0;
  sensorProgress = outputProgress = reportAt = now;
  demoAt = now - 500;
  demoStep = page = 0;
  previousUs = micros();
  digitalWrite(LED_BUILTIN, LOW);
}

bool sendWhole(HardwareSerial &port, const char *line) {
  const size_t length = strlen(line);
  return port.availableForWrite() >= int(length) &&
         port.write(reinterpret_cast<const uint8_t *>(line), length) == length;
}

void readInstrument(uint32_t now) {
  // Latch expiry before processing coincident non-wind traffic.
  if (Profile::listener && !Profile::capture) {
    wind.poll(now);
    listener.fresh(now, Profile::maxAgeMs);
  }
  for (uint8_t i = 0; i < 24; ++i) {
    const int c = Serial3.read();
    if (c < 0) break;
    if (Profile::capture) {
      if (Serial.availableForWrite() > 0) Serial.write(uint8_t(c));
      else ++usbDrops;
      continue;
    }
    if (navigator.feed(char(c), now) && BW_USB_VTG) {
      char vtg[48];
      if (navigator.vtg(now, vtg, sizeof(vtg)) && !sendWhole(Serial, vtg)) ++usbDrops;
    }
    const uint32_t invalid = listener.stats().invalid;
    const bool updated = listener.feed(char(c), now);
    if (!Profile::listener) continue;  // Monitor independently in sensor profiles.
    if (updated) {
      BoatWind::WindSample sample;
      sample.valid = true;
      sample.stampMs = listener.receivedMs();
      sample.degrees = listener.angleDeg();
      sample.mps = listener.speedMps();
      wind.accept(now, sample);
    } else if (listener.stats().invalid != invalid && !listener.fresh(now, Profile::maxAgeMs) &&
               wind.raw().valid) {
      // A checksummed relative V clears the parser's validity immediately.
      wind.fail();
    }
  }
}

void demo(uint32_t now) {
  const uint32_t count = (now - demoAt) / 500;
  if (!count) return;
  demoAt += count * 500;
  const uint8_t step = uint8_t((demoStep + count - 1) % 40);
  demoStep = (step + 1) % 40;
  if (step >= 34) return;  // Three seconds of missing observations.
  BoatWind::WindSample sample;
  sample.valid = true;
  sample.stampMs = demoAt;
  sample.degrees = float((351 + 2 * step) % 360);
  sample.mps = (step >= 20 && step <= 22) ? 0.2f : 3.7f;
  wind.accept(now, sample);
}

bool readSensors(uint32_t now) {
  acquisition.tick(link485, now);
  const auto &s = acquisition.stats();
  const uint32_t errors = s.timeouts + s.crcErrors + s.badFrames + s.outOfRange +
                          s.skewErrors + s.portErrors;
  if (errors != failures || s.good != completed) {
    // A new event is identified by completion, never by a changed measurement.
    if (errors != failures) wind.fail();
    else wind.accept(now, acquisition.sample());
    completed = s.good;
    failures = errors;
    sensorProgress = now;
  }
  // Worst case includes two quiet, TX and response deadlines plus idle time.
  return now - sensorProgress < 1700;
}

bool writeWind(uint32_t now, const BoatWind::WindSample &sample) {
  const char *line = sender.poll(now, sample.stampMs, sample.valid, sample.degrees, sample.mps);
  if (line) {
    if (BW_TX3 && !sendWhole(Serial3, line)) ++txDrops;
    if (Profile::usb == Profile::Usb::Sentences && !sendWhole(Serial, line)) ++usbDrops;
  }
  const auto &s = sender.stats();
  if (s.produced + s.suppressed != slots) {
    slots = s.produced + s.suppressed;
    outputProgress = now;
  }
  return now - outputProgress < uint32_t(settings.periodMs) + 100;
}

void report(uint32_t now, const BoatWind::WindSample &sample) {
  if (now - reportAt < 1000) return;
  reportAt = now;
  char line[64];
  const auto &raw = wind.raw();
  const auto &o = sender.stats();
  switch (page) {
    case 0:
      snprintf(line, sizeof(line), "reason=%u warn=%u sid=%u seq=%" PRIu32 "\r\n",
               unsigned(wind.reason()), unsigned(wind.warnings()), unsigned(wind.sid()),
               wind.sequence());
      break;
    case 1:
      snprintf(line, sizeof(line), "deg10=%d raw10=%d cmps=%d strength=%u\r\n",
               sample.valid ? int(sample.degrees * 10 + 0.5f) % 3600 : -1,
               raw.valid ? int(raw.degrees * 10 + 0.5f) : -1,
               raw.valid ? int(raw.mps * 100 + 0.5f) : -1, unsigned(wind.strength() * 100));
      break;
    case 2:
      snprintf(line, sizeof(line), "good=%" PRIu32 " faults=%" PRIu32 " rx=%" PRIu32 "\r\n",
               completed, failures, listener.stats().apparent);
      break;
    case 3:
      snprintf(line, sizeof(line), "loopUs=%" PRIu32 " lateMs=%" PRIu32 " missed=%" PRIu32 "\r\n",
               lateLoopsUs, o.maxLateMs, o.missed);
      break;
    case 4:
      snprintf(line, sizeof(line), "txDrop=%" PRIu32 " usbDrop=%" PRIu32 " canDrop=%" PRIu32 "\r\n",
               txDrops, usbDrops, gateway.drops());
      break;
    case 5:
      snprintf(line, sizeof(line), "wdt=%u retry=%u store=%u gen=%" PRIu32 "\r\n",
               unsigned(guard.active()), unsigned(guard.retry()), unsigned(store.state()),
               store.generation());
      break;
    case 6: {
      const auto &n = navigator.stats();
      snprintf(line, sizeof(line), "rmc=%" PRIu32 " gga=%" PRIu32 " dpt=%" PRIu32 " bad=%" PRIu32 "\r\n",
               n.rmc, n.gga, n.depth, n.bad);
      break;
    }
    case 7: {
      const auto &n = navigator.poll(now);
      snprintf(line, sizeof(line), "sog10=%d cog10=%d depth10=%ld fix=%u\r\n",
               n.sog ? int(n.knots*10+.5f) : -1, n.cog ? int(n.courseDeg*10+.5f)%3600 : -1,
               n.depth ? long(n.depthM*10+.5f) : -1L, unsigned(n.gga ? n.fix : 0));
      break;
    }
    case 8:
      snprintf(line, sizeof(line), "imu=%u imuFail=%" PRIu32 " page=%u ref=%d\r\n",
               unsigned(attitude.valid), motionFaults, unsigned(knob.screen+1),
               knob.selected ? int(knob.track) : -1);
      break;
    default:
      snprintf(line, sizeof(line), "roll10=%d pitch10=%d mag10=%d\r\n",
               attitude.valid ? int(attitude.roll*10) : -9999,
               attitude.valid ? int(attitude.pitch*10) : -9999,
               attitude.magnetic ? int(attitude.heading*10) : -1);
  }
  page = (page + 1) % 10;
  if (!sendWhole(Serial, line)) ++usbDrops;
}

void loop() {
  const uint32_t now = millis();
  if (!running) {
    console.tick(store, now);
    return;
  }
#if BW_TEST_WATCHDOG_STALL
  // Physical acceptance probe only. The profile rejects every field-output
  // source. A healthy build reaches 500 ms, then deliberately stops feeding.
  if (now >= 500) {
    Serial.println(guard.retry() ? F("WATCHDOG_PROBE retry=1") : F("WATCHDOG_PROBE retry=0"));
    Serial.flush();
    for (;;) {}
  }
#endif
  const uint32_t us = micros();
  if (us - previousUs > lateLoopsUs) lateLoopsUs = us - previousUs;
  previousUs = us;
  bool sensorOk = true, outputOk = true, gatewayOk = true;
  // Service the final stop bit first. At 4800 baud the RX3 ring can
  // absorb the five bytes arriving during an 8-byte Modbus request.
  if (Profile::sensors) sensorOk = readSensors(now);
  if (link485.transmitting()) return;
  if (Profile::listener || Profile::sensors) readInstrument(now);
  if (!Profile::capture) {
    navigator.poll(now);
    if (Profile::demo) demo(now);
    const auto &sample = wind.poll(now);
    outputOk = writeWind(now, sample);
    if (BW_CAN) gatewayOk = gateway.service(now, sample, wind.sid());
#if BW_CONTROLS
    noInterrupts();
    const int8_t steps = encoder.take();
    interrupts();
    knob.update(steps, pageButton.press(now, digitalRead(Pins05::pageButton) == LOW));
#endif
#if BW_MOTION
    motion.tick(now);
    attitude = motion.value();
    motionFaults = motion.faults();
#endif
#if BW_DISPLAY
    panel.tick(now, {sample, wind, navigator.poll(now), attitude, knob,
                     completed, failures, lateLoopsUs, sender.stats().missed,
                     txDrops+usbDrops+gateway.drops(), motionFaults});
#endif
    if (Profile::usb == Profile::Usb::Diagnostics) report(now, sample);
  }
  if (!sensorOk || !outputOk || !gatewayOk || txDrops || usbDrops || gateway.drops())
    digitalWrite(LED_BUILTIN, HIGH);
  guard.tick(now, sensorOk, outputOk, gatewayOk);
}
