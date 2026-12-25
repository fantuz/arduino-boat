// Run with node tests/v05/lcd.test.js. Exercise the distributed Wasm sketch.
"use strict";
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");
const source = name => fs.readFileSync(path.join(__dirname, "../../tools/lcd05", name), "utf8");
const {Firmware, Feeds} = vm.runInNewContext(
  source("firmware.js") + "\n" + source("feeds.js") + "\n({Firmware, Feeds})",
  {WebAssembly, atob: s => Buffer.from(s, "base64").toString("latin1")}
);

// Reconstruct the LCD from the actual short UTFT writes, including erasures.
const yPos = [12, 52, 86, 120, 154, 188, 222, 256, 291];
const rows = Array(9);
const usb = [];
const rects = [];
const d = new WebAssembly.Instance(Firmware, {panel: {
  usb(ptr, size) {
    usb.push(Buffer.from(d.memory.buffer, ptr, size).toString("ascii"));
  },
  rect(x, y, w, h, color) {
    if (x === 0) rows.fill(" ".repeat(28));
    rects.push([x, y, w, h, color]);
  },
  print(ptr, x, y, color) {
    const row = yPos.indexOf(y);
    const col = (x - 16) / 16;
    const bytes = Buffer.from(d.memory.buffer, ptr, 5);
    const size = bytes.indexOf(0);
    assert.ok(row >= 0 && Number.isInteger(col) && col >= 0 && col + size <= 28);
    assert.ok(size >= 1 && size <= 4);
    assert.equal(color, row === 0 ? 0x3ce7ce : row === 1 ? 0xffc344 :
      row === 8 ? 0x87b1d0 : 0xe5f3fc);
    rows[row] = rows[row].slice(0, col) + bytes.toString("ascii", 0, size) +
      rows[row].slice(col + size);
  }
}}).exports;

let now = 0;
function until(ms) {
  assert.ok(ms >= now);
  while (now < ms) {
    d.step(-1);
    ++now;
  }
}

// One loop per virtual millisecond, 480 bytes per second (4800 baud 8N1).
function receive(line, expected = 1) {
  const start = now;
  const frame = line + "\r\n";
  for (let i = 0; i < frame.length; ++i) {
    until(start + Math.ceil((i + 1) * 1000 / 480) - 1);
    const result = d.step(frame.charCodeAt(i));
    ++now;
    assert.equal(result, i === frame.length - 1 ? expected : 0, line);
  }
  return now;
}

function press(index, title) {
  d.control(0, -1);
  assert.equal(d.page(), index);
  assert.equal(rows[0], title.padEnd(20) + "RX3  " + (index + 1) + "/4");
}
const values = () => rows.slice(1, 8).map(line => line.slice(16).trim());
d._initialize();
d.imu(1, 7, -2, 359, -1.2);
d.start(1);
assert.deepEqual(rects, [
  [0, 0, 480, 320, 0], [16, 39, 448, 1, 0x0f596b], [16, 277, 448, 1, 0x0f596b]
]);
const [rmc, depth, gga, wind] = Feeds.batch("sail", 0);
const gpsAt = receive(rmc);
receive(depth);
receive(gga);
const windAt = receive(wind);
until(800);
assert.equal(d.reference(), -1);
assert.equal(rows[0], "APPARENT WIND       RX3  1/4");
assert.match(rows[1], /LIVE  W00/);
assert.deepEqual(values().slice(1), ["35.0", "12.6", "6.5", "7.0", "358.0", "8.7"]);
assert.equal(rows[8].trim(), "WIND BRIDGE  0.5  /  BENCH");

press(1, "NAVIGATION");
assert.deepEqual(values(), ["120000", "7.0", "358.0", "--", "58.0", "0.6", "3.5"]);
for (const [steps, ref, delta] of [[-1, 359, "1.0"], [1, 0, "2.0"], [-5, 355, "-3.0"]]) {
  d.control(steps, -2);
  assert.equal(d.reference(), ref);
  assert.equal(values()[3], delta);
  assert.equal(rows[8].trim(), "REF " + String(ref).padStart(3, "0") + " T     DISPLAY ONLY");
}
press(2, "MOTION");
assert.deepEqual(values(), ["7.0", "-2.0", "359.0", "-1.2", "2.1", "10.0", "0"]);
press(3, "DIAGNOSTICS");
assert.deepEqual(values(), ["0", "0", "0", "1000", "0", "0", "0"]);
press(0, "APPARENT WIND");

// Rejected and true wind frames must never refresh an apparent wind fix.
receive(wind.slice(0, -2) + "FF", 5);
receive(Feeds.sentence("WIMWV,361,R,4.0,N,A"), 4);
receive(Feeds.sentence("WIMWV,22,T,4.0,N,A"), 2);
until(windAt + 1499);
d.control(0, 0);
assert.match(rows[1], /LIVE/);
until(windAt + 1500);
d.control(0, 0);
assert.match(rows[1], /STALE/);
assert.deepEqual(values().slice(1), ["--", "--", "--", "7.0", "358.0", "8.7"]);
until(gpsAt + 3000);
d.control(0, 0);
assert.deepEqual(values().slice(4), ["--", "--", "8.7"]);
until(3700);
assert.equal(values()[6], "--");
for (const line of [rmc, depth, gga, wind]) receive(line);
until(4400);
assert.match(rows[1], /LIVE/);
assert.deepEqual(values().slice(1), ["35.0", "12.6", "6.5", "7.0", "358.0", "8.7"]);
receive(Feeds.sentence("WIMWV,,R,,N,V"), 3);
d.control(0, 0);
assert.match(rows[1], /NO DATA/);

d.imu(0, 0, 0, 0, 0);
until(4800);
d.control(0, 2);
assert.deepEqual(values(), ["--", "--", "--", "--", "2.1", "10.0", "1"]);
d.imu(1, -3, 2, 0.5, 1.1);
until(10000);
assert.deepEqual(values(), ["-3.0", "2.0", "0.5", "1.1", "--", "--", "1"]);
assert.equal(usb.length, 10);
assert.equal(usb[0], "reason=1 warn=0 sid=0 seq=0\r\n");
assert.equal(usb[3], "loopUs=1000 lateMs=0 missed=0\r\n");
assert.equal(usb[8], "imu=1 imuFail=1 page=3 ref=355\r\n");
console.log("LCD firmware passed: four pages, controls, RX3, motion and USB.");
