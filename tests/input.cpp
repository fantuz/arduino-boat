// c++ -std=c++11 -Isrc tests/input.cpp src/BoatNmeaInput.cpp -o /tmp/boat-input
#include "BoatNmeaInput.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <string>

using BoatWind::NmeaInput;

static std::string wire(const std::string &payload) {
  const char *digits = "0123456789ABCDEF";
  unsigned crc = 0;
  for (char c : payload) crc ^= unsigned(c);
  return "$" + payload + "*" + digits[crc >> 4] + digits[crc & 15] + "\r\n";
}

static unsigned send(NmeaInput &in, const std::string &bytes, uint32_t now) {
  unsigned updates = 0;
  for (char c : bytes) {
    if (in.feed(c, now)) {
      assert(c == '\n');
      ++updates;
    }
  }
  return updates;
}

int main() {
  NmeaInput in;
  assert(!in.fresh(0, 1500));
  // Independent wire examples. The final LF commits the reading.
  assert(!send(in, "noise$WIMWV,65.5,R,7.2,N,A*10\r", 1));
  assert(in.feed('\n', 2));
  assert(in.angleDeg() == 65.5f && std::fabs(in.speedMps() - 3.704f) < 0.001f);
  assert(in.receivedMs() == 2 && std::string(in.talker()) == "WI");
  assert(send(in, "$WIMWV,39,R,1.3,M,A*06\r\n", 3));
  assert(std::fabs(in.speedMps() - 1.3f) < 0.001f);
  assert(send(in, wire("IIMWV,360.0,R,36,K,A"), 4));
  assert(in.angleDeg() == 0 && in.speedMps() == 10);
  assert(std::string(in.talker()) == "II");

  // Other bus traffic is counted but must never update apparent wind.
  assert(!send(in, wire("IIMWV,10,T,99,N,A") + wire("IIVPW,3,N,1.5,M") +
                   wire("GPRMC,123456,V,,,,,,,,,,") + wire("GPVTG,12,T,,M,2,N,3.7,K") +
                   wire("IIVHW,,T,,M,5,N,9.26,K") + wire("IIDBT,1,f,0.3,M,0.2,F") +
                   wire("PAMWV,0,R,1,M,A"), 50));
  const BoatWind::InputStats &s = in.stats();
  assert(s.apparent == 3 && s.theoretical == 1 && s.other == 2);
  assert(s.vpw == 1 && s.rmc == 1 && s.vtg == 1 && s.vhw == 1);
  assert(!send(in, wire("IIMWV,,T,,,V"), 60) && in.fresh(60, 1500));
  assert(!send(in, wire("IIMWV,,R,,,V"), 61) && !in.fresh(61, 1500));
  assert(s.invalid == 2 && in.receivedMs() == 4);
  assert(send(in, wire("WIMWV,0,R,0,M,A"), 62));
  assert(!send(in, "$WIMWV,39,R,1.3,M,A*16\r\n$WIMWV,39,R,1.3,M,A*0Z\r\n", 63));
  assert(s.badChecksum == 2 && in.receivedMs() == 62);

  for (const char *bad : {
      "WIMWV,,R,1,M,A", "WIMWV,361,R,1,M,A", "WIMWV,3..5,R,1,M,A",
      "WIMWV,3,X,1,M,A", "WIMWV,3,RR,1,M,A", "WIMWV,3,R,-1,M,A",
      "WIMWV,3,R,NaN,M,A", "WIMWV,3,R,1e2,M,A", "WIMWV,3,R,201,M,A",
      "WIMWV,3,R,721,K,A", "WIMWV,3,R,400,N,A", "WIMWV,3,R,1,,A",
      "WIMWV,3,R,1,NN,A", "WIMWV,3,R,1,X,A", "WIMWV,3,R,1,M,X",
      "WIMWV,3,R,1,M", "WIMWV,3,R,1,M,A,", "WIMWV,3,R,1,M,A*FF"}) {
    const uint32_t before = s.malformed;
    assert(!send(in, wire(bad), 64) && s.malformed == before + 1);
  }
  assert(in.receivedMs() == 62 && in.fresh(64, 1500));
  const std::string maxBody = "IIXYZ," + std::string(70, '0');
  assert(wire(maxBody).size() == 82);
  assert(!send(in, wire(maxBody) + wire(maxBody + "0"), 65));
  assert(s.other == 3 && s.overflow == 1);
  assert(!send(in, "$WIMWV,39,R,1.3,M,A*06\n$WIMWV,39,R,1.3,M,A\r\n", 66));
  assert(!send(in, "$WIMWV,39,", 100));
  assert(!send(in, "R,1.3,M,A*06\r\n", 1100));  // Partial frame too old.
  assert(send(in, "$broken" + wire("WIMWV,20,R,5,M,A"), 1200));

  // Frame and age cross the millis rollover. Expiry stays latched afterward.
  assert(!send(in, "$WIMWV,39,R,1.3,M,A*06\r", UINT32_MAX - 2));
  assert(in.feed('\n', 1));
  assert(send(in, wire("WIMWV,90,R,200,M,A"), UINT32_MAX - 5));
  assert(in.fresh(3, 10) && !in.fresh(4, 10));
  assert(!in.fresh(UINT32_MAX - 4, 10));
  assert(send(in, wire("WIMWV,270,R,0,N,A"), 42) && in.fresh(42, 10));
  std::puts("NMEA 0183 listener tests passed");
}
