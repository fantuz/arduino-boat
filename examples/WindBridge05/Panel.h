#pragma once
#include "Profile.h"
#include "src/Nav.h"
#include "src/Controls.h"
#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#if BW_DISPLAY
#include <UTFT.h>
#if defined(USE_UNO_SHIELD_ON_MEGA) || defined(DISABLE_ILI9481)
#error "Use the standard Mega parallel bus and enable ILI9481 in UTFT"
#endif
extern uint8_t BigFont[];
#endif

namespace Boat05 {

// The knob changes only this local reference. No steering or calibration writes.
struct Knob {
  uint16_t track = 0;
  uint8_t screen = 0;
  bool selected = false;
  void update(int8_t steps, bool press) {
    if (press) screen = uint8_t((screen + 1) % 4);
    if (!steps) return;
    track = uint16_t((int(track) + 360 + steps) % 360);
    selected = true;
  }
};

#if BW_DISPLAY
struct PanelState {
  const BoatWind::WindSample &sample;
  const Boat04::Wind &filter;
  const NavData &nav;
  const Attitude &imu;
  const Knob &knob;
  uint32_t good, failed, gapUs, missed, drops, imuFaults;
};

class Panel {
  static const uint8_t width = 28, rows = 9, burst = 4;
  // Late construction matters. UTFT's constructor makes D22-D37 outputs.
  static UTFT &display() {
    static UTFT screen(CTE32HR, Pins05::lcdRS, Pins05::lcdWR, Pins05::lcdCS, Pins05::lcdReset);
    return screen;
  }
  char shown[rows][width] = {};
  char line[width+1] = {};
  uint8_t row = 0, column = 0, view = 255;
  uint32_t last = 0;
  bool done = true;

  static const char *status(uint8_t r) {
    switch (r) {
      case Boat04::Wind::Valid: return "LIVE";
      case Boat04::Wind::Calm: return "CALM";
      case Boat04::Wind::Stale: return "STALE";
      case Boat04::Wind::Failed: return "NO DATA";
      case Boat04::Wind::Range: return "RANGE";
      case Boat04::Wind::Dispersed: return "VARIABLE";
      case Boat04::Wind::BadConfig: return "CONFIG";
      default: return "WAIT";
    }
  }

  void number(const char *title, float v, bool valid, bool compass = false) {
    if (!valid || !(v > -100000 && v < 100000)) {
      snprintf(line, sizeof(line), "%-16s%12s", title, "--");
      return;
    }
    long n = long((v < 0 ? -v : v) * 10 + .5f);
    if (compass) n %= 3600;
    char value[14];
    snprintf(value, sizeof(value), "%s%ld.%d", v < 0 ? "-" : "", n / 10, int(n % 10));
    snprintf(line, sizeof(line), "%-16s%12.12s", title, value);
  }

  void count(const char *title, uint32_t value) {
    snprintf(line, sizeof(line), "%-16s%12" PRIu32, title, value);
  }

  void format(const PanelState &s) {
    const auto &n = s.nav;
    const auto &a = s.imu;
    const auto &k = s.knob;
    if (row == 0) {
      const char *title = view == 0 ? "APPARENT WIND" : view == 1 ? "NAVIGATION" :
                          view == 2 ? "MOTION" : "DIAGNOSTICS";
      const char *origin = Profile::demo ? "DEMO" : Profile::listener ? "RX3" :
                           Profile::analog ? "ANALOG" : "DIGITAL";
      snprintf(line, sizeof(line), "%-16s%7s  %u/4", title, origin, unsigned(view+1));
    } else if (row == 8) {
      if (k.selected)
        snprintf(line, sizeof(line), "REF %03u T     DISPLAY ONLY", unsigned(k.track));
      else
        snprintf(line, sizeof(line), "WIND BRIDGE  0.5  /  BENCH");
    } else if (view == 0) {
      const auto &w = s.sample;
      switch (row) {
        case 1: snprintf(line, sizeof(line), "STATUS    %10s  W%02u", status(s.filter.reason()),
                         unsigned(s.filter.warnings())); break;
        case 2: number("ANGLE  deg R", w.degrees, w.valid, true); break;
        case 3: number("WIND   kn", w.mps * 1.9438445f, w.valid); break;
        case 4: number("WIND   m/s", w.mps, w.valid); break;
        case 5: number("SOG    kn", n.knots, n.sog); break;
        case 6: number("COG    deg T", n.courseDeg, n.cog, true); break;
        case 7: number("DEPTH  m XDCR", n.depthM, n.depth); break;
      }
    } else if (view == 1) {
      switch (row) {
        case 1: snprintf(line, sizeof(line), "UTC  HHMMSS %16s", n.rmc ? n.utc : "--"); break;
        case 2: number("SOG    kn", n.knots, n.sog); break;
        case 3: number("COG    deg T", n.courseDeg, n.cog, true); break;
        case 4: {
          float delta = k.track - n.courseDeg;
          if (delta > 180) delta -= 360;
          if (delta < -180) delta += 360;
          number("REF-COG deg", delta, n.cog && k.selected);
          break;
        }
        case 5: number("WP BRG deg T", n.bearingDeg, n.waypoint, true); break;
        case 6: number("WP DIST nm", n.distanceNm, n.waypoint); break;
        case 7: number("WP VMG kn", n.vmgKnots, n.vmg); break;
      }
    } else if (view == 2) {
      switch (row) {
        case 1: number("ROLL   deg", a.roll, a.valid); break;
        case 2: number("PITCH  deg", a.pitch, a.valid); break;
        case 3: number("MAG uncal deg", a.heading, a.magnetic, true); break;
        case 4: number("GYRO Z deg/s", a.gyroZ, a.valid); break;
        case 5: number("ALT    m", n.altitudeM, n.altitude); break;
        case 6: number("SATELLITES", n.sats, n.gga); break;
        case 7: count("IMU FAULTS", s.imuFaults); break;
      }
    } else {
      switch (row) {
        case 1: count("WIND SEQUENCE", s.filter.sequence()); break;
        case 2: count("GOOD PAIRS", s.good); break;
        case 3: count("SENSOR FAULTS", s.failed); break;
        case 4: count("LOOP MAX us", s.gapUs); break;
        case 5: count("MISSED MWV", s.missed); break;
        case 6: count("OUTPUT DROPS", s.drops); break;
        case 7: count("IMU FAULTS", s.imuFaults); break;
      }
    }
    const size_t len = strlen(line);
    memset(line + len, ' ', width - len);
    line[width] = 0;
  }

 public:
  void begin() {
    auto &t = display();
    t.InitLCD(LANDSCAPE);
    t.clrScr();
    t.setFont(BigFont);
    t.setBackColor(0, 0, 0);
    t.setColor(15, 89, 107);
    t.drawLine(16, 39, 463, 39);
    t.drawLine(16, 277, 463, 277);
    memset(shown, ' ', sizeof(shown));
    view = 255;
    done = true;
  }

  void tick(uint32_t now, const PanelState &s) {
    if (view != s.knob.screen || (done && now - last >= 160)) {
      view = s.knob.screen;
      done = false;
      row = column = 0;
      last = now;
    }
    if (done) return;
    if (column == 0) format(s);
    // A single short write per pass. Spaces overwrite expired digits.
    while (column < width && shown[row][column] == line[column]) ++column;
    if (column < width) {
      const uint8_t size = width - column < burst ? uint8_t(width-column) : burst;
      char part[burst+1];
      memcpy(part, line+column, size);
      part[size] = 0;
      auto &t = display();
      if (row == 0) t.setColor(60, 231, 206);
      else if (row == 8) t.setColor(135, 177, 208);
      else if (row == 1) t.setColor(255, 195, 68);
      else t.setColor(229, 243, 252);
      const int y = row == 0 ? 12 : row == 8 ? 291 : 52 + (row-1)*34;
      t.print(part, 16 + 16*column, y);
      memcpy(shown[row]+column, part, size);
      column += size;
    }
    if (column == width) {
      column = 0;
      if (++row == rows) done = true;
    }
  }
};
#endif
}  // namespace Boat05
