// SEN0482 vane (ID 2) + SEN0483 cups (ID 3). See docs/digital-wind.png.
// Both ship as ID 2. Commission the cups ALONE before connecting the pair.
#include <BoatWind.h>
#include <string.h>

const BoatWind::Adapter ADAPTER = {-1, true};  // Automatic direction, see docs/adapters.md
BoatWind::Vane revision = BoatWind::Vane::V2;

enum Mode { BOTH, VANE2, SPEED2, SPEED3, PAUSED };
Mode mode = BOTH;
uint32_t lastPoll = 0;
bool freshSpeed2 = false;

void setup() {
  Serial.begin(115200);
  BoatWind::begin(ADAPTER);
  Serial.println(F("DigitalWind: BOTH. Keep factory ID 2 sensors separate."));
  Serial.println(F("Newline commands: BOTH, VANE2, SPEED2, SPEED3, V1, V2"));
}

void setAddress() {
  if (mode != SPEED2 || !freshSpeed2 || uint32_t(millis() - lastPoll) > 1500) {
    Serial.println(F("Blocked. Get a valid SPEED2 reading with ONLY the SEN0483 attached."));
    return;
  }
  mode = PAUSED;
  freshSpeed2 = false;
  const char *error = BoatWind::assignCupsId3();
  if (error) {
    Serial.print(F("Write unconfirmed: "));
    Serial.println(error);
  } else {
    Serial.println(F("Write acknowledged."));
  }
  Serial.println(F("Paused. Power-cycle the cups alone, then send SPEED3 to verify."));
}

void command(const char *line) {
  if (!strcmp(line, "SET SPEED 3")) {
    setAddress();
    return;
  }
  freshSpeed2 = false;
  if (!strcmp(line, "BOTH")) mode = BOTH;
  else if (!strcmp(line, "VANE2")) mode = VANE2;
  else if (!strcmp(line, "SPEED3")) mode = SPEED3;
  else if (!strcmp(line, "SPEED2")) {
    mode = SPEED2;
    Serial.println(F("Check ONLY SEN0483 is connected. The software cannot identify the device."));
    Serial.println(F("After confirming speed changes, SET SPEED 3 saves ID 3 once."));
  }
  else if (!strcmp(line, "V1")) revision = BoatWind::Vane::V1;
  else if (!strcmp(line, "V2")) revision = BoatWind::Vane::V2;
  else {
    Serial.println(F("Unknown command"));
    return;
  }
  Serial.println(line);
}

void loop() {
  while (const char *line = BoatWind::nextCommand()) command(line);
  if (mode == PAUSED || uint32_t(millis() - lastPoll) < 1000) return;
  lastPoll = millis();

  if (mode == BOTH) {
    const BoatWind::Reading angle = BoatWind::readVane(revision);
    const BoatWind::Reading speed = BoatWind::readCups(3);
    BoatWind::report(angle, speed);
    return;
  }

  // Single-device commissioning. A valid response cannot prove sensor type.
  const BoatWind::Reading r = mode == VANE2 ? BoatWind::readVane(revision)
                                            : BoatWind::readCups(mode == SPEED2 ? 2 : 3);
  freshSpeed2 = mode == SPEED2 && !r.error;
  if (r.error) {
    Serial.print(F("ERROR "));
    Serial.println(r.error);
    return;
  }
  Serial.print(F("raw="));
  Serial.print(r.raw);
  Serial.print(mode == VANE2 ? F(" deg=") : F(" mps="));
  Serial.println(r.value, 1);
}
