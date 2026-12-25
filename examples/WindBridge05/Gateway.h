#pragma once
#include <BoatAcquisition.h>

#ifndef BW_CAN
#define BW_CAN 0
#endif

// Transport contract: poll services the node every pass, send tries one current
// frame, cancel retires a still-pending hardware request. Nothing is replayed.
namespace BoatWind {
template <class Transport>
class GatewayCore {
 protected:
  Transport port;

 public:
  void begin(uint32_t now) {
    if (started) return;
    started = true;
    slot = now;
    online = port.open();
  }

  bool service(uint32_t now, const WindSample &sample, uint8_t sid) {
    if (!started) return true;
    const bool valid = sample.valid && uint32_t(now - sample.stampMs) < 1500 &&
                       sid < 250 && sample.degrees >= 0 && sample.degrees < 360 &&
                       sample.mps >= 0 && sample.mps <= 200;
    if (pending && (uint32_t(now - sentAt) >= 20 || valid != sentValid ||
                    (valid && (sid != sentSid || sample.stampMs != sentStamp)))) {
      if (port.cancel()) ++lost;
      pending = false;
    }
    if (online) port.poll();
    // A management frame can force a new address claim between wind slots.
    if (pending && !port.ready()) {
      if (port.cancel()) ++lost;
      pending = false;
    }
    const uint32_t elapsed = now - slot;
    if (elapsed < 100) return true;
    const uint32_t periods = elapsed / 100;
    slot += periods * 100;
    if (online && !port.ready()) return true;  // No wind slots while claiming.
    lost += periods - 1;
    // A late call just before a slot may already have made a request.
    if (!online || pending ||
        !port.send(valid ? sid : 0xff, sample.mps, sample.degrees)) {
      ++lost;
    } else {
      pending = true;
      sentAt = now;
      sentSid = sid;
      sentStamp = sample.stampMs;
      sentValid = valid;
    }
    return true;  // Loop progress is independent of CAN delivery.
  }

  uint32_t drops() const { return lost; }

 private:
  uint32_t slot = 0, lost = 0, sentAt = 0, sentStamp = 0;
  uint8_t sentSid = 0;
  bool started = false, online = false, pending = false, sentValid = false;
};
}  // namespace BoatWind

#if BW_CAN
#include "MegaCan.h"
class BridgeGateway : public BoatWind::GatewayCore<MegaCan> {};
#else
class BridgeGateway {
 public:
  void begin(uint32_t) {}
  bool service(uint32_t, const BoatWind::WindSample &, uint8_t) { return true; }
  uint32_t drops() const { return 0; }
};
#endif
