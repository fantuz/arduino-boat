#pragma once
#include <stdint.h>

namespace Boat04 {

struct Settings {
  uint16_t bow10 = 0;
  uint16_t tauMs = 1000;
  uint16_t gateCms = 50;
  uint16_t periodMs = 500;
};

bool valid(const Settings &s);

// Single owner. Only access one byte when ready() permits it.
struct ByteStore {
  virtual uint16_t length() const = 0;
  virtual bool ready() const = 0;
  virtual uint8_t read(uint16_t address) = 0;
  virtual void update(uint16_t address, uint8_t value) = 0;
 protected:
  ~ByteStore() = default;
};

enum class StoreState : uint8_t {
  Disabled, RangeError, Busy, Empty, Invalid, Ready, Saving, Saved, Error
};

class Store {
 public:
  // begin() checks the reservation only. Call load() before any save.
  bool begin(ByteStore &device, int32_t base);
  bool load(Settings &out);
  // Accept a request in isolated service mode. Poll until Saved or Error.
  bool save(const Settings &s, uint32_t now);
  void tick(uint32_t now);
  StoreState state() const { return status; }
  bool busy() const { return status == StoreState::Saving || status == StoreState::Busy; }
  bool writable() const;
  uint32_t generation() const { return sequence; }

 private:
  enum class Phase : uint8_t { Invalidate, CheckMarker, Write, Verify, Commit, Confirm };
  ByteStore *memory = nullptr;
  StoreState status = StoreState::Disabled;
  uint16_t baseAddress = 0, destination = 0;
  bool protectedVersion = false;
  int8_t selected = -1;
  uint32_t sequence = 0, lastStep = 0;
  Settings current;
  uint8_t image[32] = {}, index = 0;
  Phase phase = Phase::Invalidate;
};

}  // namespace Boat04
