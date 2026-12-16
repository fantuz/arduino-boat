#pragma once
#include <Arduino.h>

class SoftwareSerial : public HardwareSerial {
 public:
  SoftwareSerial(uint8_t rx, uint8_t tx) {
    mock::rx = rx;
    mock::tx = tx;
  }
};
