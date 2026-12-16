// Build one real example per executable. See tests/README.md.
#include <Arduino.h>
#include <iostream>

#if defined(DIGITAL) == defined(ANALOG)
#error "Select one example with -DDIGITAL or -DANALOG"
#elif defined(DIGITAL)
#include "../examples/DigitalWind/DigitalWind.ino"
#else
#include "../examples/AnalogWind/AnalogWind.ino"
#endif

namespace {
using mock::Frame;
using mock::requests;

// Fixed RTU test vectors include CRC bytes, independent of the implementation.
const Frame read2 = {2, 3, 0, 0, 0, 1, 0x84, 0x39};
const Frame read3 = {3, 3, 0, 0, 0, 1, 0x85, 0xE8};
const Frame vane = {2, 3, 2, 2, 0x8F, 0xBC, 0x80};  // V2, 65.5 degrees
const Frame cups = {3, 3, 2, 0, 0x25, 0, 0x5F};     // 3.7 m/s

std::string tick(std::string cmd, std::deque<Frame> replies, uint32_t ms = 1001) {
  mock::now += ms;
  mock::responses = replies;
  mock::trace.clear();
  requests.clear();
  Serial.output.str("");
  if (!cmd.empty()) cmd += "\r\n";
  Serial.input.assign(cmd.begin(), cmd.end());
  loop();
  assert(mock::responses.empty());
  return Serial.output.str();
}

// Every regular cycle must issue just the expected reads, even on failures.
void sample(Frame direction, const std::string &expected, std::string cmd = "",
            Frame speed = cups) {
  std::deque<Frame> replies{direction};
  std::vector<Frame> reads{read2};
#ifdef DIGITAL
  replies.push_back(speed);
  reads.push_back(read3);
#else
  (void)speed;
#endif
  const auto log = tick(cmd, replies);
  assert(requests == reads);
  if (expected.empty()) {
    assert(log.find("INVALID vane=") != std::string::npos);
    assert(log.find("wind_deg=") == std::string::npos);
  } else {
    assert(log.find("wind_deg=" + expected) != std::string::npos);
  }
}

#ifdef DIGITAL
void checkAddressChange() {
  const Frame factory = {2, 3, 2, 0, 0x25, 0x3D, 0x9F};
  const Frame change = {2, 0x10, 0x10, 0, 0, 1, 2, 0, 3, 0xE3, 0x60};
  const Frame ack = {2, 0x10, 0x10, 0, 0, 1, 5, 0x3A};
  tick("SPEED2", {{}});
  tick("SET SPEED 3", {}, 0);
  assert(requests.empty());  // No valid poll.
  tick("", {factory});
  tick("SET SPEED 3", {}, 3000);
  for (auto &q : requests) assert(q == read2);  // Stale.

  for (const auto &reply : {ack, Frame{}}) {
    tick("SPEED2", {factory});
    assert(requests == std::vector<Frame>{read2});
    const auto log = tick("SET SPEED 3", {reply}, 0);
    assert(requests == std::vector<Frame>{change});
    assert(log.find(reply.empty() ? "Write unconfirmed" : "Write acknowledged") != std::string::npos);
    tick("", {}, 3000);
    assert(requests.empty());  // No retry, even after a lost acknowledgment.
    tick("SPEED3", {cups});
    assert(requests == std::vector<Frame>{read3});
  }
}
#endif
}  // namespace

int main() {
  setup();
  assert(Serial.baud == 115200 && HardwareSerial::bus != &Serial);
#ifdef __AVR_ATmega2560__
  assert(HardwareSerial::bus == &Serial1);
#else
  assert(HardwareSerial::bus && mock::rx == 2 && mock::tx == 3);
#endif
#ifdef DIGITAL
  sample(vane, "65.5 speed_mps=3.7");
  sample(vane, "", "", {});  // Lost speed.
  sample(vane, "", "", {3, 3, 2, 1, 0x45, 1, 0xE7});  // 32.5 m/s.
  checkAddressChange();
  sample(vane, "65.5", "BOTH");
#else
  sample(vane, "65.5 speed_mps=15.0");
  mock::adc = 0;
  sample(vane, "65.5 speed_mps=0.0");
  mock::adc = 682;
  sample(vane, "65.5 speed_mps=30.0");
  mock::adc = 683;
  sample(vane, "");
  mock::adc = 341;
#endif
  sample({2, 3, 2, 0, 4, 0xFD, 0x87}, "90.0", "V1");
  sample({2, 3, 2, 0, 16, 0xFD, 0x88}, "");  // Invalid sector.
  sample({2, 3, 2, 14, 16, 0xF9, 0xE8}, "0.0", "V2");  // 360 wraps.
  sample({2, 3, 2, 14, 17, 0x38, 0x28}, "");  // 360.1 degrees.
  auto corrupt = vane;
  corrupt.back() ^= 1;
  sample(corrupt, "");
  sample(cups, "");  // Wrong ID with a valid checksum.
  sample({2, 4, 2, 0, 1, 0x3C, 0xF0}, "");  // Wrong function.
  sample({2, 0x83, 2, 0x30, 0xF1}, "");     // Modbus exception.
  sample({2, 3, 2}, "");  // Truncated frame.
  sample({}, "");  // Timeout.
  mock::now = UINT32_MAX - 1012;  // Wrap while reading the next reply.
  auto echo = read2;
  echo.insert(echo.end(), vane.begin(), vane.end());
  sample(echo, "65.5", "SET SPEED 3");  // Must not write in normal operation.

  for (bool activeHigh : {true, false}) {
    BoatWind::begin({7, activeHigh});
    mock::trace.clear();
    mock::responses = {cups};
    BoatWind::readCups(3);
    assert(mock::trace == (activeHigh ? "HWFL" : "LWFH"));
  }
  std::cout << "Wind sketch tests passed\n";
}
