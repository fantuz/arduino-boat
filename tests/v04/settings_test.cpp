#include "Settings.h"
#include <cassert>
#include <cstdio>
#include <cstring>

using namespace Boat04;

namespace {
constexpr uint16_t BASE = 8;
struct Memory : ByteStore {
  uint8_t bytes[80];
  bool available = true, dropCommit = false;
  uint16_t capacity = 80, failAt = 0xffff, changes = 0, accesses = 0;
  Memory() { std::memset(bytes, 0xff, sizeof(bytes)); }
  uint16_t length() const override { return capacity; }
  bool ready() const override { return available; }
  uint8_t read(uint16_t address) override {
    assert(available && address >= BASE && address < BASE + 64);
    ++accesses;
    return bytes[address];
  }
  void update(uint16_t address, uint8_t value) override {
    if (read(address) == value || address == failAt) return;
    if (dropCommit && address == BASE + 63 && value == 0xa5) return;
    bytes[address] = value;
    ++changes;
  }
};

// Python storage.encode(0, 0, 1000, 50, 500).
const uint8_t golden[] = {
  0x42,0x57,0x43,0x46,1,8,0,0,0,0,0,0,0,0,0xe8,3,
  50,0,0xf4,1,0,0,0,0,0,0,0,0xc3,0x5f,0x29,0x1d,0xa5
};

void limits() {
  Memory m;
  Store st;
  Settings s;
  assert(!st.begin(m, -1) && st.state() == StoreState::Disabled);
  assert(!st.begin(m, -2));
  assert(!st.begin(m, 17) && st.state() == StoreState::RangeError);
  assert(!st.begin(m, INT32_MAX));
  m.capacity = 63;
  assert(!st.begin(m, 0) && !st.load(s) && !st.save(s, 0));
  assert(m.accesses == 0);
  m.capacity = 72;
  assert(st.begin(m, BASE));
  m.available = false;
  assert(!st.load(s) && st.busy());
  m.available = true;
  assert(!st.load(s) && st.state() == StoreState::Empty && st.writable());
  s.bow10 = 3600;
  assert(!st.save(s, 0));
  s.bow10 = 3599;
  s.gateCms = 201;
  assert(!st.save(s, 0));
  s.gateCms = 200;
  s.tauMs = 10001;
  assert(!st.save(s, 0));
  s.tauMs = 10000;
  s.periodMs = 501;
  assert(!st.save(s, 0) && m.changes == 0);
  s.periodMs = 1000;
  assert(valid(s));
  s.tauMs = s.gateCms = 0;
  s.periodMs = 250;
  assert(valid(s));
}

void powerCuts() {
  Memory m;
  Settings s, out;
  Store st;
  assert(st.begin(m, BASE) && !st.load(out));
  uint32_t now = 0;
  for (uint16_t generation = 0; generation < 3; ++generation) {
    s.bow10 = generation;
    assert(st.save(s, now) && st.busy());
    assert(!st.load(out) && !st.save(s, now) && !st.begin(m, BASE));
    for (int pass = 0; st.busy(); ++pass) {
      assert(pass < 150);
      const uint16_t changes = m.changes;
      st.tick(++now);
      assert(m.changes - changes <= 1);
      if (m.changes != changes) {
        m.available = false;
        now += 4;
        st.tick(now); // Another write must wait while the device is busy.
        assert(st.busy());
        m.available = true;
      }
      // Simulate a cut after every step, including between commit and readback.
      Store boot;
      assert(boot.begin(m, BASE));
      if (boot.load(out)) {
        assert(out.bow10 == generation || out.bow10 + 1 == generation);
        assert(boot.generation() == out.bow10);
      } else {
        assert(generation == 0 && !boot.writable());
      }
    }
    assert(st.state() == StoreState::Saved && st.generation() == generation);
    if (!generation) assert(std::memcmp(m.bytes + BASE, golden, 32) == 0);
    const uint16_t changes = m.changes;
    assert(st.save(s, now) && !st.busy() && changes == m.changes);
  }
}

void corruption() {
  Memory m;
  Store st;
  Settings out;
  assert(st.begin(m, BASE));
  uint8_t *a = m.bytes + BASE;
  uint8_t *b = a + 32;
  std::memcpy(a, golden, 32);
  for (unsigned i = 0; i < 256; ++i) {
    a[i / 8] ^= uint8_t(1U << (i % 8));
    assert(!st.load(out) && !st.writable());
    a[i / 8] ^= uint8_t(1U << (i % 8));
  }
  // Independently recomputed CRCs for out-of-policy records.
  const struct { uint8_t offset; uint16_t value; uint32_t crc; } malformed[] = {
    {6, 1, 0x82f3dc5dU}, {12, 3600, 0x92d0950cU}, {14, 10001, 0x9b15ec3fU},
    {16, 201, 0xb7cbbfebU}, {18, 501, 0x0a524b80U}, {20, 1, 0xbb5e5477U}
  };
  for (const auto &v : malformed) {
    a[v.offset] = uint8_t(v.value);
    a[v.offset + 1] = uint8_t(v.value >> 8);
    for (int i = 0; i < 4; ++i) a[27 + i] = uint8_t(v.crc >> (8 * i));
    assert(!st.load(out) && !st.writable());
    std::memcpy(a, golden, 32);
  }
  std::memcpy(b, golden, 32);
  assert(!st.load(out) && !st.writable()); // Equal generations.
  b[4] = 2;
  assert(st.load(out) && !st.writable() && !st.save(out, 0));
  b[4] = 1;
  b[8] = 2;
  const uint8_t crc2[] = {0x32,0x59,0x9d,0x69};
  std::memcpy(b + 27, crc2, 4);
  assert(!st.load(out) && !st.writable()); // Non-adjacent.
  std::memset(b + 8, 0xff, 4);
  const uint8_t crcMax[] = {0x53,0x69,0xde,0x38};
  std::memcpy(b + 27, crcMax, 4);
  assert(st.load(out) && st.generation() == 0);
  a[31] = 0;
  assert(st.load(out) && st.generation() == UINT32_MAX);
  out.tauMs = 900;
  assert(st.save(out, 0));
  for (uint32_t i = 0; i < 150; ++i) st.tick(i);
  assert(st.load(out) && st.generation() == 0 && out.tauMs == 900);
}

void faults() {
  for (uint16_t fail = 0; fail <= 32; ++fail) {
    Memory m;
    Settings s;
    Store st;
    std::memcpy(m.bytes + BASE, golden, 32);
    assert(st.begin(m, BASE) && st.load(s));
    s.bow10 = 200;
    if (fail == 32) m.dropCommit = true;
    else m.failAt = uint16_t(BASE + 32 + fail);
    assert(st.save(s, 0));
    for (uint32_t i = 0; i < 150; ++i) st.tick(i);
    assert(st.state() == StoreState::Error);
    assert(st.load(s) && s.bow10 == 0);
  }
  Memory m;
  Store st;
  Settings s;
  assert(st.begin(m, BASE) && !st.load(s));
  assert(st.save(s, UINT32_MAX - 20));
  m.available = false;
  st.tick(28);
  assert(st.busy());
  st.tick(29);
  assert(st.state() == StoreState::Error);
}
}  // namespace

int main() {
  limits();
  powerCuts();
  corruption();
  faults();
  std::puts("Settings and interrupted-save tests passed");
}
