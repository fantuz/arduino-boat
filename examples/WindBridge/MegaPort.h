#pragma once
#include <Arduino.h>
#include <BoatAcquisition.h>

#if !defined(__AVR_ATmega2560__)
#error "WindBridge needs the Mega 2560 hardware UARTs. Choose DigitalWind or AnalogWind on Uno R3."
#endif

// Mega 2560 only. Serial1 and, for analog cups, the ADC belong to this port.
class MegaPort : public BoatWind::SensorPort {
 public:
  void begin(BoatWind::Adapter adapter) {
    config = adapter;
    if (config.directionPin >= 0) {
      direction(false);
      pinMode(config.directionPin, OUTPUT);
    }
    Serial1.begin(9600);
  }

  int readByte() override { return Serial1.read(); }

  bool startTx(const uint8_t *data, uint8_t len) override {
    if (Serial1.availableForWrite() < len) return false;
    direction(true);
    Serial1.write(data, len);  // Sole producer, complete request fits the TX ring.
    return true;
  }

  bool txDone() override {
    // Like AVR HardwareSerial::flush, but check once and return to the caller.
    return !(UCSR1B & _BV(UDRIE1)) && (UCSR1A & _BV(TXC1));
  }

  void releaseTx() override { direction(false); }

  void startAdc() override {
    // Single A0 conversion, AVcc reference, ADC clock 16 MHz / 128.
    ADCSRB &= ~_BV(MUX5);
    ADMUX = _BV(REFS0);
    ADCSRA = _BV(ADEN) | _BV(ADSC) | _BV(ADPS2) | _BV(ADPS1) | _BV(ADPS0);
  }
  int adcResult() override { return (ADCSRA & _BV(ADSC)) ? -1 : int(ADC); }

 private:
  BoatWind::Adapter config = {-1, true};
  void direction(bool transmit) {
    if (config.directionPin >= 0)
      digitalWrite(config.directionPin, transmit == config.transmitHigh ? HIGH : LOW);
  }
};
