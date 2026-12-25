#pragma once
#include <Arduino.h>
#include <inttypes.h>
#include "src/Settings.h"

// Only called in passive mode. No EEPROM writes without boot-time service
// selection, a valid staged tuple, and a separate SAVE within 30 seconds.
class Service {
 public:
  void begin(bool selected, const Boat04::Settings &settings) {
    local = selected;
    loaded = preview = settings;
    staged = saving = bad = false;
    used = 0;
    reply(selected ? "SERVICE SHOW STATUS SET SAVE" : "PASSIVE SHOW STATUS");
  }

  void tick(Boat04::Store &store, uint32_t now) {
    if (store.state() == Boat04::StoreState::Busy) store.load(loaded);
    store.tick(now);
    if (saving && !store.busy() && Serial.availableForWrite() >= 40) {
      saving = false;
      if (store.state() == Boat04::StoreState::Saved) loaded = preview;
      reply(store.state() == Boat04::StoreState::Saved ?
            "VERIFIED reset to apply" : "SAVE FAILED inspect EEPROM");
    }
    if (staged && now - stagedAt >= 30000) staged = false;
    // Expire an abandoned partial line. Reject its remainder up to the terminator.
    if (used && now - lastByte >= 2000) bad = true;
    for (uint8_t n = 0; n < 16 && Serial.availableForWrite() >= 60; ++n) {
      const int c = Serial.read();
      if (c < 0) break;
      lastByte = now;
      if (c == '\n' || c == '\r') {
        if (!used && !bad) continue;
        buffer[used] = 0;
        if (bad) {
          staged = false;
          reply("BAD LINE");
        } else process(store, now);
        used = 0;
        bad = false;
        return;
      }
      if (c < 32 || c > 126 || used >= sizeof(buffer) - 1) bad = true;
      else buffer[used++] = char(c);
    }
  }

 private:
  bool local = false, staged = false, saving = false, bad = false;
  uint32_t stagedAt = 0, lastByte = 0;
  uint8_t used = 0;
  char buffer[40] = {};
  Boat04::Settings loaded, preview;

  static void reply(const char *line) {
    const size_t len = strlen(line);
    if (int(len + 2) > Serial.availableForWrite()) return;
    Serial.write(reinterpret_cast<const uint8_t *>(line), len);
    Serial.write('\r');
    Serial.write('\n');
  }

  void show() const {
    const auto &s = staged ? preview : loaded;
    char line[58];
    snprintf(line, sizeof(line), "%s bow=%u tau=%u gate=%u period=%u",
             staged ? "STAGED" : "VALUES", unsigned(s.bow10),
             unsigned(s.tauMs), unsigned(s.gateCms), unsigned(s.periodMs));
    reply(line);
  }

  static bool number(const char *&p, uint16_t &value, char end) {
    uint32_t n = 0;
    if (*p < '0' || *p > '9') return false;
    while (*p >= '0' && *p <= '9') {
      n = n * 10 + (*p++ - '0');
      if (n > 65535) return false;
    }
    if (*p != end) return false;
    if (end) ++p;
    value = uint16_t(n);
    return true;
  }

  void process(Boat04::Store &store, uint32_t now) {
    if (!strcmp(buffer, "STATUS")) {
      char line[60];
      snprintf(line, sizeof(line), "state=%u gen=%" PRIu32 " writable=%u staged=%u",
               unsigned(store.state()), store.generation(),
               unsigned(local && store.writable()), unsigned(staged));
      reply(line);
      return;
    }
    if (!strcmp(buffer, "SHOW")) { show(); return; }
    const bool confirmed = staged && !strcmp(buffer, "SAVE");
    staged = false;
    if (!local || !store.writable() || saving) { reply("LOCKED"); return; }
    if (confirmed) {
      saving = store.save(preview, now);
      reply(saving ? "VERIFYING" : "SAVE REFUSED");
      return;
    }
    if (!strncmp(buffer, "SET ", 4)) {
      Boat04::Settings s;
      const char *p = buffer + 4;
      if (number(p, s.bow10, ' ') && number(p, s.tauMs, ' ') &&
          number(p, s.gateCms, ' ') && number(p, s.periodMs, 0) && Boat04::valid(s)) {
        preview = s;
        stagedAt = now;
        staged = true;
        show();
        return;
      }
    }
    reply("USE SET bow10 tauMs gateCms periodMs THEN SAVE");
  }
};
