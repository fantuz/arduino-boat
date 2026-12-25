// Run with node tests/v05/serial.test.js. No browser or serial ports required.
"use strict";
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");
const {ReadableStream} = require("node:stream/web");
const {setImmediate: settle} = require("node:timers/promises");
const source = path.join(__dirname, "../../tools/lcd05/serial.js");
const browser = {};
const Receiver = vm.runInNewContext(fs.readFileSync(source, "utf8") + "\nReceiverPort", browser);

async function test() {
  const chunks = [], endings = [];
  const receiver = new Receiver(data => chunks.push(data), error => endings.push(error));
  assert.equal(Receiver.supported(), false);
  await assert.rejects(receiver.connect(), /unavailable/);

  let requests = 0, closes = 0, controller;
  const port = {
    async open(options) {
      assert.deepEqual({...options}, {baudRate: 4800, dataBits: 8, stopBits: 1,
                                     parity: "none", flowControl: "none"});
      this.readable = new ReadableStream({start(c) { controller = c; }});
    },
    async close() {
      assert.equal(this.readable.locked, false);
      ++closes;
    },
    get writable() { throw new Error("Receive only"); }
  };
  browser.navigator = {serial: {requestPort: async () => { ++requests; return port; }}};
  assert.equal(Receiver.supported(), true);
  assert.equal(requests, 0);
  await receiver.connect();
  await assert.rejects(receiver.connect(), /already active/);
  assert.equal(requests, 1);
  const parts = [Uint8Array.of(36, 87, 13), Uint8Array.of(10, 0, 255)];
  parts.forEach(bytes => controller.enqueue(bytes));
  await settle();
  assert.deepEqual(chunks, parts);
  controller.enqueue(Uint8Array.of(1));
  await Promise.all([receiver.disconnect(), receiver.disconnect()]);
  assert.deepEqual(chunks, parts);
  assert.deepEqual(endings, []);
  assert.equal(closes, 1);

  await receiver.connect();
  controller.close();
  await settle();
  await receiver.connect();
  const failure = new Error("Adapter unplugged");
  controller.error(failure);
  await settle();
  assert.deepEqual(endings, [null, failure]);
  assert.equal(closes, 3);

  const pending = receiver.connect();
  await Promise.all([assert.rejects(pending, /cancelled/), receiver.disconnect()]);
  browser.navigator.serial.requestPort = async () => ({async open() { throw new Error("Busy"); }});
  await assert.rejects(receiver.connect(), /Busy/);
  assert.equal(closes, 3);
  assert.deepEqual(endings, [null, failure]);
  console.log("Serial adapter tests passed.");
}

test().catch(error => { console.error(error); process.exitCode = 1; });
