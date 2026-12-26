#include "Nav.h"
#include <cassert>
#include <cmath>
#include <cstring>
#include <iostream>
#include <string>

using Boat05::Nav;

namespace {
const char *rmc = "GNRMC,120000.12,A,0000.000,N,00000.000,E,10.0,090.0,010101,,,A";
const char *gga = "GPGGA,120000,0000.000,N,00000.000,E,1,08,1.0,17.2,M,0.0,M,,";

std::string wire(const std::string &body) {
  const char *hex = "0123456789ABCDEF";
  unsigned sum = 0;
  for (char c : body) sum ^= static_cast<unsigned char>(c);
  return "$" + body + "*" + hex[sum >> 4] + hex[sum & 15] + "\r\n";
}

bool feed(Nav &nav, const std::string &bytes, uint32_t now) {
  bool event = false;
  for (char c : bytes) {
    event = nav.feed(c, now);
    assert(!event || c == '\n');
  }
  return event;
}

void nearValue(float actual, float expected, float tolerance = 0.001f) {
  assert(std::fabs(actual - expected) < tolerance);
}

void navigation() {
  Nav nav;
  char line[48];
  assert(!nav.vtg(0, line, sizeof(line)));
  assert(feed(nav, wire(rmc), 100));
  const auto &d = nav.poll(100);
  assert(d.rmc && d.cog && d.sog && !d.waypoint && !d.vmg);
  assert(std::strcmp(d.utc, "120000") == 0);
  nearValue(d.knots, 10);
  nearValue(d.courseDeg, 90);
  assert(nav.vtg(100, line, sizeof(line)));
  assert(std::strcmp(line, "$GNVTG,90.0,T,,M,10.0,N,18.5,K*4A\r\n") == 0);
  const size_t length = std::strlen(line);
  assert(nav.vtg(100, line, length + 1));
  assert(!nav.vtg(100, line, length) && !*line);
  assert(!nav.vtg(100, nullptr, 0));
  assert(!feed(nav, wire("WIMWV,12.0,R,8.1,N,A"), 110));
  assert(!feed(nav, wire("PGRMC,120000,V,,,,,,,010101"), 110));
  assert(d.rmc && nav.stats().rmc == 1 && !nav.stats().bad);
  assert(feed(nav, wire("GPRMC,120001,A,,,,,0.0,360,010101"), 120));
  assert(nav.vtg(120, line, sizeof(line)));
  assert(line == wire("GPVTG,0.0,T,,M,0.0,N,0.0,K"));
  assert(feed(nav, wire("IIRMC,120001,A,,,,,999.99,359.96,010101"), 121));
  assert(nav.vtg(121, line, sizeof(line)));
  assert(line == wire("IIVTG,0.0,T,,M,1000.0,N,1852.0,K"));
  assert(feed(nav, wire("GPRMC,120002,A,,,,,0.0,,010101"), 130));
  assert(d.sog && !d.cog && !nav.vtg(130, line, sizeof(line)));
  assert(feed(nav, wire("GPRMC,120003,A,,,,,,123.45,010101"), 140));
  assert(!d.sog && d.cog && !nav.vtg(140, line, sizeof(line)));
  assert(!feed(nav, wire("GNRMC,120004,V,,,,,,,010101"), 150));
  assert(!d.rmc && !d.cog && !d.sog && !*d.utc);
  assert(feed(nav, wire(rmc), 175));
  assert(!feed(nav, wire("GPRMC,120005,A,,,,,9.0,90,010101,,,N"), 200));
  assert(!d.rmc && nav.stats().invalid == 2);
}

void freshness() {
  Nav nav;
  const uint32_t start = UINT32_MAX - 1000;
  assert(feed(nav, wire(rmc), start));
  assert(!feed(nav, wire(gga), start + 100));
  assert(!feed(nav, wire("SDDPT,3.7,-0.5,50.0"), start + 200));
  const auto &d = nav.poll(start + 2999);
  assert(d.rmc && d.gga && d.altitude && d.depth && d.fix == 1 && d.sats == 8);
  nearValue(d.altitudeM, 17.2f);
  nearValue(d.depthM, 3.7f);
  char line[48];
  assert(!nav.vtg(start + 3000, line, sizeof(line)));
  assert(!d.rmc && d.gga && d.depth);
  nav.poll(start + 3100);
  assert(!d.gga && !d.altitude && d.depth);
  nav.poll(start + 3200);
  assert(!d.depth);
  nav.poll(start);
  assert(!d.rmc && !d.gga && !d.depth);
  assert(nav.stats().rmc == 1 && nav.stats().gga == 1 && nav.stats().depth == 1);
}

void depthAndAltitude() {
  Nav nav;
  const auto &d = nav.poll(0);
  feed(nav, wire("GNDBT,12.1,f,3.7,M,2.0,F"), 1);
  assert(d.depth);
  nearValue(d.depthM, 3.7f);
  feed(nav, wire("IIDPT,8.5,0.5"), 2);
  nearValue(d.depthM, 8.5f);
  feed(nav, wire("SDDBT,,f,1.5,M,,"), 3);
  nearValue(d.depthM, 1.5f);
  feed(nav, wire("SDDPT,,,,"), 4);
  assert(!d.depth);
  feed(nav, wire("GNGGA,235959.00,0000,S,00000,W,4,6,0.9,-2.5,M,0,M,,"), 5);
  assert(d.gga && d.altitude && d.fix == 4 && d.sats == 6);
  nearValue(d.altitudeM, -2.5f);
  feed(nav, wire("GPGGA,235959,0000,S,00000,W,2,10,0.9,,M,0,M,,"), 6);
  assert(d.gga && !d.altitude);
  feed(nav, wire("GPGGA,000000,,,,,0,00,,,,,,,"), 7);
  assert(!d.gga && !d.altitude && nav.stats().invalid == 2);
}

void faults() {
  Nav nav;
  assert(feed(nav, wire(rmc), 0));
  for (const char *bad : {
      "GPRMC,250000,A,,,,,2,90,010101", "GPRMC,120000,A,,,,,1e2,90,010101",
      "GPRMC,120000,A,,,,,2,361,010101", "GPRMC,120000,A,,,,,2,-90,010101",
      "GPRMC,120000,A,0060,N,00100,W,1,90,010101",
      "GPRMC,120000,A,9001,N,00100,W,1,90,010101",
      "GPRMC,120000,A,0100,X,00100,W,1,90,010101",
      "GPRMC,120000,A,0100,N,,W,1,90,010101",
      "GPGGA,120000,,,,,1,108,1.0,30,M", "GPGGA,120000,,,,,1,08,1.0,30,F",
      "SDDPT,-1.0,,", "SDDBT,10.0,f,3.0,f,1.5,F", "SDDPT,NaN",
      "SDDPT,99999999999999999", "IIRMC,,,,,,,,,,,,,,,,,,,", "GN**C,0"}) {
    const uint32_t count = nav.stats().bad;
    assert(!feed(nav, wire(bad), 500));
    assert(nav.stats().bad == count + 1);
  }
  assert(!feed(nav, "$GPRMC,120000,V*ZZ\r\n", 1000) && nav.poll(1000).rmc);
  auto broken = wire(rmc);
  broken[3] = 'D';
  assert(!feed(nav, broken, 2000));
  assert(!feed(nav, "$GNRMC,120", 2000));
  assert(!feed(nav, wire(rmc).substr(10), 3000));
  assert(!nav.poll(3000).rmc && !nav.poll(3000).depth && !nav.poll(3000).gga);
  assert(!feed(nav, wire("SDDPT,2.0").substr(0, 13) + "\n", 3010));
  assert(!nav.poll(3010).depth);
  assert(feed(nav, "$" + std::string(140, 'X') + "$XX" + wire(rmc), 3100));
  assert(nav.stats().rmc == 2 && nav.poll(3100).rmc);
}

void waypoint() {
  Nav nav;
  assert(nav.setWaypoint(0, 1));
  assert(feed(nav, wire(rmc), 1));
  const auto &d = nav.poll(1);
  assert(d.waypoint && d.vmg);
  nearValue(d.bearingDeg, 90);
  nearValue(d.distanceNm, 60.04046f);
  nearValue(d.vmgKnots, 10);
  assert(nav.setWaypoint(0, -1) && !d.waypoint);
  feed(nav, wire(rmc), 2);
  nearValue(d.bearingDeg, 270);
  nearValue(d.vmgKnots, -10);
  assert(nav.setWaypoint(1, 0));
  feed(nav, wire(rmc), 3);
  nearValue(d.bearingDeg, 0);
  nearValue(d.vmgKnots, 0);
  assert(nav.setWaypoint(0, -179.5f));
  feed(nav, wire("GPRMC,010101,A,0000,S,17930,E,1,90,010101"), 4);
  nearValue(d.distanceNm, 60.04046f);
  nearValue(d.bearingDeg, 90);
  feed(nav, wire("GPRMC,010102,A,0000,S,17930,W,1,90,010101"), 5);
  assert(!d.waypoint && !d.vmg);
  feed(nav, wire("GPRMC,010103,A,0000,S,00030,E,1,90,010101"), 6);
  assert(!d.waypoint && !d.vmg);
  feed(nav, wire("GPRMC,010104,A,0000,S,17930,E,,90,010101"), 7);
  assert(d.waypoint && !d.vmg);
  feed(nav, wire("GPRMC,010105,A,,,,,10,90,010101"), 8);
  assert(!d.waypoint && !d.vmg);
  feed(nav, wire(rmc), 9);
  assert(d.waypoint && d.vmg);
  nav.poll(3009);
  assert(!d.waypoint && !d.vmg);
  assert(nav.setWaypoint(-1.5f, -2.5f));
  feed(nav, wire("GPRMC,010106,A,0030.000,S,00230.0,W,1,180,010101"), 3010);
  assert(d.waypoint && d.vmg);
  nearValue(d.distanceNm, 60.04046f);
  nearValue(d.bearingDeg, 180);
  nearValue(d.vmgKnots, 1);
  nav.clearWaypoint();
  assert(!d.waypoint && !d.vmg);
  assert(!nav.setWaypoint(91, 0) && !nav.setWaypoint(0, -181));
  feed(nav, wire(rmc), 3011);
  assert(!d.waypoint && !d.vmg);
}

void deterministicNoise() {
  Nav nav;
  uint32_t state = 0x57a1d05u;
  uint32_t now = UINT32_MAX - 5000;
  Boat05::NavStats previous{};
  for (uint32_t i = 0; i < 250000; ++i) {
    state = state * 1664525u + 1013904223u;
    char byte = char((state >> 24) & 0x7f);
    if (i % 997 == 0) byte = '$';
    else if (i % 991 == 0) byte = '\r';
    else if (i % 983 == 0) byte = '\n';
    nav.feed(byte, now);
    if ((i & 7) == 0) ++now;
    if (i % 4096 == 0) {
      const auto &d = nav.poll(now);
      const auto &s = nav.stats();
      assert(s.rmc >= previous.rmc && s.gga >= previous.gga &&
             s.depth >= previous.depth && s.invalid >= previous.invalid && s.bad >= previous.bad);
      assert(!d.rmc || ((!d.sog || (d.knots >= 0 && d.knots < 1000)) &&
                        (!d.cog || (d.courseDeg >= 0 && d.courseDeg < 360))));
      assert(!d.gga || (d.fix >= 1 && d.fix <= 8 && d.sats <= 99));
      assert(!d.depth || (d.depthM >= 0 && d.depthM <= 12000));
      previous = s;
    }
  }
  assert(feed(nav, wire(rmc), now));
  assert(nav.poll(now).rmc && nav.stats().rmc >= 1);
}
}  // namespace

int main() {
  navigation();
  freshness();
  depthAndAltitude();
  faults();
  waypoint();
  deterministicNoise();
  std::cout << "Navigation receiver, VTG, waypoint projection and expiry passed\n";
}
