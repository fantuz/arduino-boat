#pragma once
#include "src/Settings.h"

#if defined(ARDUINO_ARCH_AVR)
#include <avr/eeprom.h>
#else
#include <string.h>
#endif

namespace Boat04 {

struct AvrStorage : ByteStore {
#if defined(ARDUINO_ARCH_AVR)
  uint16_t length() const override { return E2END + 1U; }
  bool ready() const override { return eeprom_is_ready(); }
  uint8_t read(uint16_t address) override {
    return eeprom_read_byte(reinterpret_cast<const uint8_t *>(address));
  }
  void update(uint16_t address, uint8_t value) override {
    eeprom_update_byte(reinterpret_cast<uint8_t *>(address), value);
  }
#else
  // Host integration fixture. No devices or files are accessed.
  uint8_t bytes[4096];
  bool available = true;
  AvrStorage() { memset(bytes, 0xff, sizeof(bytes)); }
  uint16_t length() const override { return uint16_t(sizeof(bytes)); }
  bool ready() const override { return available; }
  uint8_t read(uint16_t address) override { return bytes[address]; }
  void update(uint16_t address, uint8_t value) override { bytes[address] = value; }
#endif
};

}  // namespace Boat04
