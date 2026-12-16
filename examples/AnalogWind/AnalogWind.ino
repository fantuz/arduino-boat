// SEN0482 vane (ID 2) + SEN0170 voltage cups. See docs/analog-wind.png.
// Fit 10 kOhm from yellow to A0 and 20 kOhm from A0 to shared ground.
#include <BoatWind.h>
#include <string.h>

const BoatWind::Adapter ADAPTER = {-1, true};  // Automatic direction, see docs/adapters.md
const float ADC_REF_V = 5.00f;  // Replace with the measured 5 V rail for DEFAULT reference.
BoatWind::Vane revision = BoatWind::Vane::V2;
uint32_t lastPoll = 0;

void setup() {
  Serial.begin(115200);
  BoatWind::begin(ADAPTER);
  Serial.println(F("AnalogWind: SEN0170 on A0. Send V1 or V2 for the vane."));
}

void loop() {
  while (const char *line = BoatWind::nextCommand()) {
    if (!strcmp(line, "V1")) revision = BoatWind::Vane::V1;
    else if (!strcmp(line, "V2")) revision = BoatWind::Vane::V2;
    else {
      Serial.println(F("Unknown command"));
      continue;
    }
    Serial.println(line);
  }
  if (uint32_t(millis() - lastPoll) < 1000) return;
  lastPoll = millis();

  const BoatWind::Reading angle = BoatWind::readVane(revision);
  const BoatWind::Reading speed = BoatWind::readAnalogCups(A0, ADC_REF_V);
  BoatWind::report(angle, speed);
}
