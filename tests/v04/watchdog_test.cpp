#include "Watchdog.h"
#include <cassert>
#include <cstdio>

using namespace Boat04;

static void resets() {
  Watchdog guard;
  RetryToken token = {};
  assert(!guard.begin(token, 8, 0, false, true, true, false)); // No valid token.
  assert(!guard.tick(100, true, true, true));
  assert(guard.begin(token, 1, 0, false, true, true, false));
  assert(guard.active() && !guard.retry());
  assert(guard.begin(token, 2, 0, false, true, true, false));
  assert(guard.begin(token, 8, 0, false, true, true, false));
  assert(guard.active() && guard.retry());
  assert(!guard.begin(token, 8, 0, false, true, true, false));
  assert(!guard.begin(token, 2, 0, false, true, true, false));
  assert(guard.begin(token, 1, 0, false, true, true, false));
  assert(guard.begin(token, 8, 0, false, true, true, false));
  assert(!guard.begin(token, 2, 0, false, true, true, false));
  assert(!guard.begin(token, 1, 0, true, true, true, true)); // Local service.
  assert(!guard.tick(200, true, true, true));

  for (unsigned cause = 0; cause < 256; ++cause) {
    assert(guard.begin(token, 1, 0, false, true, true, true));
    const bool accepted = guard.begin(token, uint8_t(cause), 0, false, true, true, true);
    assert(accepted == (cause == 1 || cause == 2 || cause == 8));
    if (!accepted) assert(!guard.begin(token, 8, 0, false, true, true, true));
  }
  for (unsigned bit = 0; bit < 32; ++bit) {
    assert(guard.begin(token, 1, 0, false, true, true, false));
    if (bit < 16) token.signature ^= uint16_t(1U << bit);
    else if (bit < 24) token.value ^= uint8_t(1U << (bit - 16));
    else token.inverse ^= uint8_t(1U << (bit - 24));
    assert(!guard.begin(token, 8, 0, false, true, true, false));
  }
}

static void votes() {
  Watchdog guard;
  RetryToken token = {};
  const uint32_t start = UINT32_MAX - 49;
  assert(guard.begin(token, 1, start, false, true, true, false));
  assert(!guard.tick(49, true, true, true));
  assert(guard.tick(50, true, true, false)); // CAN disabled.
  assert(!guard.tick(50, true, true, false));
  assert(!guard.tick(150, false, true, true)); // Previous vote expired.
  assert(!guard.tick(250, true, false, true));
  assert(guard.tick(350, true, true, false));
  assert(guard.tick(900, true, true, false));
  assert(!guard.tick(901, true, true, false)); // No burst after late loop.
  assert(guard.begin(token, 1, 0, false, true, true, true));
  assert(!guard.tick(100, true, true, false));
  // Timeouts, stale suppression, and handled bus faults all resolve due work.
  for (uint32_t i = 200; i <= 600000; i += 100) assert(guard.tick(i, true, true, true));
  assert(guard.begin(token, 1, 0, false, false, true, false));
  assert(guard.tick(100, false, true, false));
}

int main() {
  resets();
  votes();
  std::puts("Watchdog reset and progress tests passed");
}
