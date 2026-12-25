// Build the actual v0.5 loop for a WebAssembly reactor. Only the PC host
// supplies time, buttons, serial bytes and a synthetic I2C register bank.
#include "../../examples/WindBridge05/WindBridge05.ino"

#define HOST(name) extern "C" __attribute__((export_name(#name)))
static_assert(Profile::listener && BW_PANEL && !BW_TX3 && !BW_CAN, "RX3 preview only");

HOST(start) void start(bool simulatedWaypoint) {
  setup();
  if (simulatedWaypoint) navigator.setWaypoint(.005f, .008f);
  loop();
}

HOST(imu) void imu(bool enabled, float roll, float pitch, float heading, float gyroZ) {
  Wire.update(enabled, roll, pitch, heading, gyroZ);
}

HOST(page) int activePage() { return knob.screen; }
HOST(reference) int reference() { return knob.selected ? int(knob.track) : -1; }

HOST(control) void control(int steps, int pageIndex) {
  // A complete button click is supplied as a pair of already-held contact
  // states. Backdate the leading edge to let the button debounce at the
  // current clock, even when the user has paused replay to inspect a fix.
  if (pageIndex == -1) {
    pc::button = LOW;
    pageButton.press(pc::now - 30, true);
    loop();
    pc::button = HIGH;
    pageButton.press(pc::now - 30, false);
    loop();
  } else if (pageIndex >= 0 && pageIndex < 4) {
    knob.screen = uint8_t(pageIndex);  // PC-only direct page shortcut.
  }
  // From either latch position, two transitions make one physical step.
  while (steps) {
    int &first = steps > 0 ? pc::b : pc::a;
    int &second = steps > 0 ? pc::a : pc::b;
    first ^= 1;
    pc::edge();
    second ^= 1;
    pc::edge();
    loop();
    steps += steps > 0 ? -1 : 1;
  }
  // Force a complete view on direct interaction, without advancing time.
  // In normal playback the firmware still draws four characters per pass.
  panel.begin();
  for (int i = 0; i < 80; ++i) loop();
}

// Classify a frame by the firmware parser that consumed it. The two parsers
// also see each other's traffic. Do not double-count malformed envelopes.
HOST(step) int step(int byte) {
  ++pc::now;
  Serial3.incoming = byte;
  if (byte < 0) { loop(); return 0; }
  const auto n = navigator.stats();
  const auto w = listener.stats();
  loop();
  const auto &nn = navigator.stats();
  const auto &ww = listener.stats();
  if (ww.badChecksum != w.badChecksum) return 5;
  if (nn.bad != n.bad || ww.malformed != w.malformed || ww.overflow != w.overflow) return 4;
  if (nn.invalid != n.invalid || ww.invalid != w.invalid) return 3;
  if (nn.rmc != n.rmc || nn.gga != n.gga || nn.depth != n.depth || ww.apparent != w.apparent)
    return 1;
  return byte == '\n' ? 2 : 0;
}
