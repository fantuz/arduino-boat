// Run with node tests/v05/feeds.test.js. No browser or serial ports required.
"use strict";
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");
const source = path.join(__dirname, "../../tools/lcd05/feeds.js");
const feeds = vm.runInNewContext(fs.readFileSync(source, "utf8") + "\nFeeds");

assert.equal(feeds.sentence("WIMWV,35.0,R,12.6,N,A"), "$WIMWV,35.0,R,12.6,N,A*20");
for (const mode of ["sail", "bow", "loss"]) {
  for (let tick = 0; tick < 1440; ++tick) {
    const lines = feeds.batch(mode, tick);
    const bytes = lines.reduce((sum, line) => sum + line.length + 2, 0);
    assert.ok(bytes > 0 && bytes <= 240);
    for (const line of lines) {
      assert.match(line, /^\$[A-Z]{5},[ -~]+\*[0-9A-F]{2}$/);
      assert.ok(line.length + 2 <= 82);
      let checksum = 0;
      for (const ch of line.slice(1, -3)) checksum ^= ch.charCodeAt(0);
      assert.equal(checksum, parseInt(line.slice(-2), 16));
    }
    const has = type => lines.some(line => line.slice(3, 6) === type);
    const even = tick % 2 === 0;
    const t = Math.floor(tick / 2) % 30;
    const loss = mode === "loss";
    assert.equal(has("GGA"), loss ? !even : even);
    assert.equal(has("MWV"), !loss || t < 13 || t >= 17);
    assert.equal(has("RMC"), even && (!loss || t < 20 || t >= 25));
    assert.equal(has("DPT"), even && (!loss || t < 6 || t >= 12));
    if (has("RMC")) assert.equal(lines[0].split(",")[2], loss && t === 19 ? "V" : "A");
  }
}

function bow(tick) {
  return Number(feeds.batch("bow", tick).find(s => s.startsWith("$WIMWV,")).split(",")[1]);
}
assert.deepEqual([5, 6, 7].map(bow), [359, 0, 1]);
assert.deepEqual([23, 24, 25].map(bow), [1, 0, 359]);

for (let t = 0; t < 720; ++t) {
  const a = feeds.attitude(t);
  assert.ok(Math.abs(a.roll) < 20 && Math.abs(a.pitch) < 10);
  assert.ok(a.heading >= 0 && a.heading < 360);
  const delta = feeds.attitude(t + 0.001).heading - a.heading;
  const rate = ((delta + 540) % 360 - 180) * 1000;
  assert.ok(Math.abs(a.gyroZ - rate) < 0.001);
}
console.log("LCD synthetic feeds passed.");
