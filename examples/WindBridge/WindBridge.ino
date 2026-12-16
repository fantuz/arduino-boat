// Mega 2560. Select the source, UART output and USB behavior in BridgeConfig.h.
// RX3 needs an external isolated listener. Never join TX2 to the incoming talker.
#include <Arduino.h>
#include <inttypes.h>
#include <BoatAcquisition.h>
#include <BoatNmeaInput.h>
#include <BoatNmeaOutput.h>
#include "BridgeConfig.h"
#include "MegaPort.h"

MegaPort sensorPort;
BoatWind::Acquisition acquisition;
BoatWind::NmeaInput listener;
BoatWind::NmeaOutput sender;
const BoatWind::OutputConfig outputConfig = Settings::output();
uint32_t txDrops = 0, usbDrops = 0;
uint32_t previousUs = 0, maxLoopUs = 0, maxAgeMs = 0;
bool ready = false;

// Commit a whole sentence or skip it. No waiting on congested TX buffers.
bool sendLine(HardwareSerial &port, const char *line) {
  const size_t n = strlen(line);
  if (port.availableForWrite() < int(n)) return false;
  return port.write(reinterpret_cast<const uint8_t *>(line), n) == n;
}

void setup() {
  Serial.begin(115200);
  Serial3.begin(Settings::INPUT_BAUD);  // D15 RX3 only. D14 stays unwired.
  UCSR3B &= ~_BV(TXEN3);
  if (Settings::TALK) Serial2.begin(Settings::OUTPUT_BAUD);
  const uint32_t now = millis();
  ready = sender.begin(outputConfig, now, Settings::FIRST_DELAY_MS);
  if (Settings::USE_SENSORS) {
    sensorPort.begin(Settings::ADAPTER);
    ready = acquisition.begin(Settings::sensors(), now) && ready;
  }
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, ready ? LOW : HIGH);
  if (Settings::USB == Settings::Usb::Diagnostics) previousUs = micros();
}

void serviceListener(uint32_t now) {
  // Bounded work even with continuous input. Leave a failed line out of MWV output.
  for (uint8_t i = 0; i < 24; ++i) {
    const int c = Serial3.read();
    if (c < 0) break;
    listener.feed(char(c), now);
    if (Settings::USB == Settings::Usb::Capture) {
      if (Serial.availableForWrite() > 0) Serial.write(uint8_t(c));
      else ++usbDrops;
    }
  }
}

BoatWind::WindSample currentWind(uint32_t now) {
  if (Settings::USE_SENSORS) return acquisition.sample();
  BoatWind::WindSample sample;
  if (Settings::SOURCE == Settings::Source::Listener) {
    sample.valid = listener.fresh(now, outputConfig.maxAgeMs);
    sample.stampMs = listener.receivedMs();
    sample.degrees = listener.angleDeg();
    sample.mps = listener.speedMps();
  } else {
    // Deterministic USB-only simulator. Crosses north, then pauses for 3 s.
    const uint32_t step = (now / 500) % 40;
    const uint32_t last = step < 34 ? step : 33;
    sample.stampMs = now - (step - last) * 500 - now % 500;
    sample.valid = true;
    sample.degrees = float((350 + last) % 360);
    sample.mps = 3.0f + float(last % 10) / 10;
  }
  return sample;
}

void diagnostics(uint32_t now) {
  static uint32_t previous = 0;
  static uint8_t page = 0;
  if (now - previous < 1000) return;
  previous = now;
  const auto &s = acquisition.stats();
  const auto &n = listener.stats();
  const auto &o = sender.stats();
  char line[64];
  switch (page) {
    case 0: snprintf(line, sizeof(line), "MWV_R=%" PRIu32 " MWV_T=%" PRIu32 " VPW=%" PRIu32 "\r\n",
                     n.apparent, n.theoretical, n.vpw); break;
    case 1: snprintf(line, sizeof(line), "RMC=%" PRIu32 " VTG=%" PRIu32 " VHW=%" PRIu32 "\r\n",
                     n.rmc, n.vtg, n.vhw); break;
    case 2: snprintf(line, sizeof(line), "checksum=%" PRIu32 " invalid=%" PRIu32 " frame=%" PRIu32 "\r\n",
                     n.badChecksum, n.invalid, n.malformed + n.overflow); break;
    case 3: snprintf(line, sizeof(line), "good=%" PRIu32 " timeout=%" PRIu32 " crc=%" PRIu32 "\r\n",
                     s.good, s.timeouts, s.crcErrors); break;
    case 4: snprintf(line, sizeof(line), "maxMs=%" PRIu32 " skewMs=%" PRIu32 " errors=%" PRIu32 "\r\n",
                     s.maxCycleMs, s.maxSkewMs, s.badFrames + s.outOfRange + s.skewErrors + s.portErrors); break;
    case 5: snprintf(line, sizeof(line), "lateMs=%" PRIu32 " missed=%" PRIu32 " txDrop=%" PRIu32 "\r\n",
                     o.maxLateMs, o.missed, txDrops); break;
    case 6: snprintf(line, sizeof(line), "sentences=%" PRIu32 " silent=%" PRIu32 " usbDrop=%" PRIu32 "\r\n",
                     o.produced, o.suppressed, usbDrops); break;
    default: snprintf(line, sizeof(line), "loopUs=%" PRIu32 " ageMs=%" PRIu32 " acqMiss=%" PRIu32 "\r\n",
                      maxLoopUs, maxAgeMs, s.missed);
  }
  page = (page + 1) % 8;
  if (!sendLine(Serial, line)) ++usbDrops;
}

void loop() {
  if (Settings::USB == Settings::Usb::Diagnostics) {
    const uint32_t us = micros();
    if (us - previousUs > maxLoopUs) maxLoopUs = us - previousUs;
    previousUs = us;
  }
  const uint32_t now = millis();
  serviceListener(now);
  if (txDrops || usbDrops) digitalWrite(LED_BUILTIN, HIGH);
  if (Settings::USB == Settings::Usb::Capture) return;
  if (!ready) return;
  if (Settings::USE_SENSORS) acquisition.tick(sensorPort, now);
  const BoatWind::WindSample wind = currentWind(now);
  const char *line = sender.poll(now, wind.stampMs, wind.valid, wind.degrees, wind.mps);
  if (line) {
    if (Settings::TALK && !sendLine(Serial2, line)) ++txDrops;
    if (Settings::USB == Settings::Usb::Sentences && !sendLine(Serial, line)) ++usbDrops;
  }
  if (Settings::USB == Settings::Usb::Diagnostics) {
    const uint32_t age = now - wind.stampMs;
    if (line && wind.valid && age < outputConfig.maxAgeMs && age > maxAgeMs)
      maxAgeMs = age;
    diagnostics(now);
  }
}
