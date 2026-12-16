#include "Settings.h"
#include <string.h>

namespace Boat04 {

bool valid(const Settings &s) {
  return s.bow10 < 3600 && s.tauMs <= 10000 && s.gateCms <= 200 &&
      (s.periodMs == 250 || s.periodMs == 500 || s.periodMs == 1000);
}

namespace {
constexpr uint8_t COMMIT = 0xa5;

uint16_t get16(const uint8_t *b) {
  return uint16_t(b[0] | (uint16_t(b[1]) << 8));
}

uint32_t get32(const uint8_t *b) {
  return get16(b) | (uint32_t(get16(b + 2)) << 16);
}

void put16(uint8_t *b, uint16_t v) {
  b[0] = uint8_t(v);
  b[1] = uint8_t(v >> 8);
}

void put32(uint8_t *b, uint32_t v) {
  put16(b, uint16_t(v));
  put16(b + 2, uint16_t(v >> 16));
}

// CRC-32/ISO-HDLC over bytes 0..26, matching the offline model.
uint32_t checksum(const uint8_t *b) {
  uint32_t crc = 0xffffffffU;
  for (uint8_t i = 0; i < 27; ++i) {
    crc ^= b[i];
    for (uint8_t bit = 0; bit < 8; ++bit)
      crc = (crc >> 1) ^ ((crc & 1U) ? 0xedb88320U : 0U);
  }
  return ~crc;
}

void encode(uint8_t *b, const Settings &s, uint32_t seq) {
  memset(b, 0, 32);
  memcpy(b, "BWCF", 4);
  b[4] = 1;
  b[5] = 8;
  put32(b + 8, seq);
  put16(b + 12, s.bow10);
  put16(b + 14, s.tauMs);
  put16(b + 16, s.gateCms);
  put16(b + 18, s.periodMs);
  put32(b + 27, checksum(b));
  b[31] = COMMIT;
}

Settings fields(const uint8_t *b) {
  Settings s;
  s.bow10 = get16(b + 12);
  s.tauMs = get16(b + 14);
  s.gateCms = get16(b + 16);
  s.periodMs = get16(b + 18);
  return s;
}

bool decode(const uint8_t *b, bool &protectedVersion) {
  if (b[31] != COMMIT || memcmp(b, "BWCF", 4) != 0) return false;
  if (b[4] != 1) {
    protectedVersion = true;
    return false;
  }
  if (b[5] != 8 || b[6] || b[7]) return false;
  for (uint8_t i = 20; i < 27; ++i) if (b[i]) return false;
  return get32(b + 27) == checksum(b) && valid(fields(b));
}
}  // namespace

bool Store::begin(ByteStore &device, int32_t base) {
  if (status == StoreState::Saving) return false;
  memory = nullptr;
  status = StoreState::Disabled;
  sequence = 0;
  selected = -1;
  if (base == -1) return false;
  if (base < 0 || base > int32_t(device.length()) - 64) {
    status = StoreState::RangeError;
    return false;
  }
  baseAddress = uint16_t(base);
  memory = &device;
  status = StoreState::Busy;
  return true;
}

bool Store::load(Settings &out) {
  if (!memory || status == StoreState::Saving) return false;
  status = StoreState::Busy;
  if (!memory->ready()) return false;  // Retry load after the previous write ends.
  uint8_t slots[2][32];
  bool blank = true;
  protectedVersion = false;
  for (uint8_t i = 0; i < 64; ++i) {
    const uint8_t value = memory->read(uint16_t(baseAddress + i));
    slots[i / 32][i % 32] = value;
    if (value != 0xff) blank = false;
  }
  const bool a = decode(slots[0], protectedVersion);
  const bool b = decode(slots[1], protectedVersion);
  selected = -1;
  sequence = 0;
  status = blank ? StoreState::Empty : StoreState::Invalid;
  if (a && b) {
    const uint32_t diff = get32(slots[1] + 8) - get32(slots[0] + 8);
    if (diff != 1 && diff != UINT32_MAX) return false;
    selected = diff == 1 ? 1 : 0;
  } else if (a || b) {
    selected = a ? 0 : 1;
  } else return false;
  sequence = get32(slots[selected] + 8);
  out = current = fields(slots[selected]);
  status = StoreState::Ready;
  return true;
}

bool Store::writable() const {
  return !protectedVersion && (status == StoreState::Empty ||
         status == StoreState::Ready || status == StoreState::Saved);
}

bool Store::save(const Settings &s, uint32_t now) {
  if (!valid(s) || !writable() || !memory->ready()) return false;
  if (selected >= 0 && current.bow10 == s.bow10 && current.tauMs == s.tauMs &&
      current.gateCms == s.gateCms && current.periodMs == s.periodMs) {
    status = StoreState::Saved;
    return true;
  }
  encode(image, s, selected < 0 ? 0 : sequence + 1U);
  destination = uint16_t(baseAddress + (selected == 0 ? 32 : 0));
  phase = Phase::Invalidate;
  status = StoreState::Saving;
  lastStep = now;
  return true;
}

void Store::tick(uint32_t now) {
  if (status != StoreState::Saving) return;
  if (!memory->ready()) {
    if (now - lastStep >= 50) status = StoreState::Error;
    return;
  }
  lastStep = now;
  const uint16_t marker = uint16_t(destination + 31);
  switch (phase) {
    case Phase::Invalidate:
      memory->update(marker, 0);
      phase = Phase::CheckMarker;
      break;
    case Phase::CheckMarker:
      if (memory->read(marker) != 0) status = StoreState::Error;
      index = 0;
      phase = Phase::Write;
      break;
    case Phase::Write:
      memory->update(uint16_t(destination + index), image[index]);
      if (++index == 31) {
        index = 0;
        phase = Phase::Verify;
      }
      break;
    case Phase::Verify:
    case Phase::Confirm:
      // Compare the full image (including CRC) before and after commit.
      if (memory->read(uint16_t(destination + index)) !=
          (index == 31 && phase == Phase::Verify ? 0 : image[index])) {
        status = StoreState::Error;
        return;
      }
      if (++index < 32) break;
      if (phase == Phase::Verify) {
        phase = Phase::Commit;
      } else {
        current = fields(image);
        sequence = get32(image + 8);
        selected = destination == baseAddress ? 0 : 1;
        status = StoreState::Saved;
      }
      break;
    case Phase::Commit:
      memory->update(marker, COMMIT);
      index = 0;
      phase = Phase::Confirm;
      break;
  }
}
}  // namespace Boat04
