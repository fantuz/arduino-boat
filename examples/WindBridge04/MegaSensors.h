#pragma once
#include "Profile.h"

// Hardware port for the shared v0.2 RTU state machine. On reset manual DE
// also needs external bias to receive. No sensor port is opened in service.
class MegaSensors final : public BoatWind::SensorPort {
 public:
  void begin() {
    if (Profile::adapter.directionPin >= 0) {
      releaseTx();
      pinMode(Profile::adapter.directionPin, OUTPUT);
    }
    Serial1.begin(9600);
  }

  int readByte() override { return Serial1.read(); }

  bool startTx(const uint8_t *request, uint8_t count) override {
    if (Serial1.availableForWrite() < count) return false;
    setDirection(true);
    if (Serial1.write(request, count) == count) return true;
    releaseTx();
    return false;
  }

  bool txDone() override {
    // Check both the software transmit queue and the final stop bit.
    return !(UCSR1B & _BV(UDRIE1)) && (UCSR1A & _BV(TXC1));
  }

  void releaseTx() override { setDirection(false); }

  void startAdc() override {
    // Single, non-blocking A0 conversion. The Mega owns this ADC and AVcc.
    ADCSRB &= ~_BV(MUX5);
    ADMUX = _BV(REFS0);
    ADCSRA = _BV(ADEN) | _BV(ADSC) | _BV(ADPS2) | _BV(ADPS1) | _BV(ADPS0);
  }

  int adcResult() override { return (ADCSRA & _BV(ADSC)) ? -1 : int(ADC); }

 private:
  void setDirection(bool tx) {
    const auto &a = Profile::adapter;
    if (a.directionPin >= 0)
      digitalWrite(a.directionPin, tx == a.transmitHigh ? HIGH : LOW);
  }
};
