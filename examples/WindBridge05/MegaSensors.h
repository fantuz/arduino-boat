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
    Serial2.begin(9600);
  }

  int readByte() override { return Serial2.read(); }

  bool startTx(const uint8_t *request, uint8_t count) override {
    if (Serial2.availableForWrite() < count) return false;
    transmitting_ = true;
    setDirection(true);
    if (Serial2.write(request, count) == count) return true;
    releaseTx();
    return false;
  }

  bool txDone() override {
    // Check both the software transmit queue and the final stop bit.
    return !(UCSR2B & _BV(UDRIE2)) && (UCSR2A & _BV(TXC2));
  }

  void releaseTx() override { setDirection(false); transmitting_ = false; }
  bool transmitting() const { return transmitting_; }

  void startAdc() override {
    // Single-ended AVcc conversion. MUX5 selects the upper bank A8..A15.
    constexpr uint8_t channel = Pins05::cups - 54;
    ADCSRB = (ADCSRB & ~_BV(MUX5)) | ((channel & 8) ? _BV(MUX5) : 0);
    ADMUX = _BV(REFS0) | (channel & 7);
    ADCSRA = _BV(ADEN) | _BV(ADSC) | _BV(ADPS2) | _BV(ADPS1) | _BV(ADPS0);
  }

  int adcResult() override { return (ADCSRA & _BV(ADSC)) ? -1 : int(ADC); }

 private:
  bool transmitting_ = false;
  void setDirection(bool tx) {
    const auto &a = Profile::adapter;
    if (a.directionPin >= 0)
      digitalWrite(a.directionPin, tx == a.transmitHigh ? HIGH : LOW);
  }
};
