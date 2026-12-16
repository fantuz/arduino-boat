#include "Watchdog.h"

namespace Boat04 {
namespace {
constexpr uint16_t SIGNATURE = 0xb04d;
enum : uint8_t { Fresh = 0x39, Retried = 0x72 };

void record(volatile RetryToken &token, uint8_t state) {
  token.signature = 0;
  token.value = state;
  token.inverse = uint8_t(~state);
  token.signature = SIGNATURE;
}

uint8_t mask(bool acquisition, bool mwv, bool can) {
  return uint8_t((acquisition ? 1 : 0) | (mwv ? 2 : 0) | (can ? 4 : 0));
}
}  // namespace

bool Watchdog::begin(volatile RetryToken &token, uint8_t cause, uint32_t now,
                     bool service, bool acquisition, bool mwv, bool can) {
  const bool fresh = token.signature == SIGNATURE && token.value == Fresh &&
                     token.inverse == uint8_t(~Fresh);
  const bool allow = cause == 1 || (fresh && (cause == 2 || cause == 8));
  // A watchdog retry consumes the token before arming. Ambiguous causes,
  // damage and an external reset after a retry all select passive recovery.
  spent = !allow || cause == 8;
  record(token, spent ? Retried : Fresh);
  armed = !service && allow;
  required = mask(acquisition, mwv, can);
  lastWindow = now;
  return armed;
}

bool Watchdog::tick(uint32_t now, bool acquisitionHealthy, bool mwvHealthy, bool canHealthy) {
  if (!armed || now - lastWindow < 100) return false;
  // The caller supplies fresh, post-service votes on each pass. Never carry
  // a healthy vote into a later window, or replay feeds after a late pass.
  lastWindow = now;
  return (mask(acquisitionHealthy, mwvHealthy, canHealthy) & required) == required;
}
}  // namespace Boat04
