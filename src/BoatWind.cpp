#include "BoatWind.h"
#include "WindPort.h"
#include <string.h>

namespace BoatWind {

void begin(Adapter adapter) {
  Port::begin(adapter);
}

static uint16_t crc16(const uint8_t *bytes, uint8_t length) {
  uint16_t crc = 0xffff;
  while (length--) {
    crc ^= *bytes++;
    for (uint8_t bit = 0; bit < 8; ++bit) {
      crc = (crc >> 1) ^ ((crc & 1) ? 0xa001 : 0);
    }
  }
  return crc;
}

// Only FC03 (one holding register) and the one FC16 setup write are used.
// Each call consumes a complete reply or returns an error; no automatic retries.
static const char *exchange(uint8_t *request, uint8_t length, uint16_t &raw) {
  const uint16_t crc = crc16(request, length - 2);
  request[length - 2] = uint8_t(crc);
  request[length - 1] = uint8_t(crc >> 8);
  if (!Port::send(request, length)) return "short write";

  uint8_t reply[11];
  uint8_t used = 0;
  const uint32_t start = millis();
  uint32_t last = start;
  while (uint32_t(millis() - start) < 250) {
    if (Port::bus.available()) {
      if (used == sizeof(reply)) return "extra bytes";
      const int next = Port::bus.read();
      if (next < 0) return "serial read";
      reply[used++] = uint8_t(next);
      last = millis();
      // Discard a complete local echo from a non-muting transceiver.
      if (used == length && memcmp(reply, request, length) == 0) used = 0;
    } else if (used && uint32_t(millis() - last) >= 5) {
      break;
    }
  }
  if (!used) return "timeout";
  if (used < 5) return "short frame";
  if (crc16(reply, used) != 0) return "bad CRC";
  if (reply[0] != request[0]) return "wrong ID";
  if (used == 5 && reply[1] == (request[1] | 0x80)) return "Modbus exception";
  if (reply[1] != request[1]) return "wrong function";
  if (request[1] == 0x03) {
    if (used != 7 || reply[2] != 2) return "wrong length";
    raw = (uint16_t(reply[3]) << 8) | reply[4];
  } else if (used != 8 || memcmp(reply, request, 6) != 0) {
    return "bad write reply";
  }
  return nullptr;
}

static Reading readRegister(uint8_t id, uint16_t maximum) {
  uint8_t query[] = {id, 3, 0, 0, 0, 1, 0, 0};
  Reading result = {0, 0, nullptr};
  if (!id || id > 247) {
    result.error = "invalid ID";
    return result;
  }
  result.error = exchange(query, sizeof(query), result.raw);
  if (!result.error && result.raw > maximum) result.error = "out of range";
  return result;
}

Reading readVane(Vane revision) {
  const bool sectors = revision == Vane::V1;
  Reading r = readRegister(2, sectors ? 15 : 3600);
  if (!r.error) r.value = sectors ? r.raw * 22.5f : (r.raw % 3600) / 10.0f;
  return r;
}

Reading readCups(uint8_t id) {
  Reading r = readRegister(id, 324);
  if (!r.error) r.value = r.raw / 10.0f;
  return r;
}

Reading readAnalogCups(uint8_t pin, float referenceVolts) {
  Reading r = {uint16_t(analogRead(pin)), 0, nullptr};
  // Yellow -> 10 kOhm -> A0 -> 20 kOhm -> GND. Restore sensor volts.
  const float volts = (r.raw / 1023.0f) * referenceVolts * 1.5f;
  if (!(referenceVolts > 0 && volts >= 0 && volts <= 5.0f)) r.error = "check A0";
  else r.value = volts * 6.0f;
  return r;
}

const char *assignCupsId3() {
  // Addressed FC16, holding register 0x1000, one value. Never broadcast.
  uint8_t query[] = {2, 0x10, 0x10, 0, 0, 1, 2, 0, 3, 0, 0};
  uint16_t unused = 0;
  return exchange(query, sizeof(query), unused);
}

const char *nextCommand() {
  static char line[24];
  static uint8_t used = 0;
  static bool invalid = false;
  while (Serial.available()) {
    const int c = Serial.read();
    if (c == '\r' || c == '\n') {
      line[used] = '\0';
      const bool ready = used || invalid;
      if (invalid) line[0] = '\0';  // Never execute a truncated command.
      used = 0;
      invalid = false;
      if (ready) return line;
    } else if (c < ' ' || c > '~' || used == sizeof(line) - 1) {
      invalid = true;
    } else {
      line[used++] = char(c);
    }
  }
  return nullptr;
}

void report(const Reading &angle, const Reading &speed) {
  if (angle.error || speed.error) {
    Serial.print(F("INVALID vane="));
    Serial.print(angle.error ? angle.error : "ok");
    Serial.print(F(" speed="));
    Serial.println(speed.error ? speed.error : "ok");
    return;
  }
  Serial.print(F("wind_deg="));
  Serial.print(angle.value, 1);
  Serial.print(F(" speed_mps="));
  Serial.print(speed.value, 1);
  Serial.print(F(" vane_raw="));
  Serial.print(angle.raw);
  Serial.print(F(" speed_raw="));
  Serial.println(speed.raw);
}

}  // namespace BoatWind
