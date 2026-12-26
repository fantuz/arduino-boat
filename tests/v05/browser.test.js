// Optional end-to-end check with Playwright. Inject a fake port before any
// page script runs. Never request real hardware or transmit any bytes.
"use strict";
const {chromium} = require("playwright");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const {pathToFileURL} = require("node:url");

async function captureScreens(page, preview) {
  // Reset and freeze in one browser task. The demo has already supplied
  // its first 630 ms of data, independent of CI speed or keyboard timing.
  const captures = await page.evaluate(() => {
    const click = id => document.getElementById(id).click();
    click("reset");
    click("pause");
    for (let i = 0; i < 16; ++i) click("inc");
    const lcd = document.getElementById("lcd");
    const sheet = document.createElement("canvas");
    sheet.width = 976;
    sheet.height = 656;
    const ctx = sheet.getContext("2d");
    ctx.fillStyle = "#26323e";
    ctx.fillRect(0, 0, sheet.width, sheet.height);
    const images = Array.from(document.querySelectorAll(".pages button"), (button, i) => {
      button.click();
      ctx.drawImage(lcd, 4 + (i % 2) * 488, 4 + Math.floor(i / 2) * 328);
      return {text: lcd.getAttribute("aria-label"), data: lcd.toDataURL("image/png")};
    });
    return {images, sheet: sheet.toDataURL("image/png")};
  });

  function png(data, width, height) {
    const bytes = Buffer.from(data.split(",")[1], "base64");
    assert.equal(bytes.subarray(0, 8).toString("hex"), "89504e470d0a1a0a");
    assert.equal(bytes.readUInt32BE(16), width);
    assert.equal(bytes.readUInt32BE(20), height);
    return bytes;
  }
  const names = ["wind", "navigation", "motion", "diagnostics"];
  const {dir, name} = path.parse(preview);
  const folder = path.join(dir, name);
  assert.equal(captures.images.length, names.length);
  assert.equal(new Set(captures.images.map(img => img.data)).size, names.length);
  fs.mkdirSync(folder, {recursive:true});
  captures.images.forEach(({text, data}, i) => {
    const title = text.split("\n")[0];
    assert.ok(title.endsWith((i + 1) + "/4") && title.includes(names[i].toUpperCase()), title);
    assert.match(text, /REF 016 T/);
    fs.writeFileSync(path.join(folder, names[i] + ".png"), png(data, 480, 320));
  });
  fs.writeFileSync(preview, png(captures.sheet, 976, 656));
  console.log("Captured four native LCDs and the combined preview.");
}

async function checkDownloads(page, width) {
  const base = "https://fantuz.github.io/arduino-boat/";
  const sheets = ["ports","lcd","controls","motion","digital","analog","manual",
    "manual-analog","nmea","can","bench","checklist"];
  // Check link actionability without navigating away or downloading from the network.
  const project = page.locator('header a#projectSource[target="_blank"][rel~="noopener"]');
  await project.click({trial:true});
  assert.match(await project.innerText(), /GitHub/);
  assert.equal(await project.getAttribute("href"), "https://github.com/fantuz/arduino-boat");
  const pdf = page.locator('a#wiringPdf[target="_blank"][rel~="noopener"]');
  const offline = page.locator("a#offlineZip[download]");
  await pdf.click({trial:true});
  await offline.click({trial:true});
  assert.equal(await pdf.getAttribute("href"), base + "wiring05/windbridge05.pdf");
  assert.equal(await offline.getAttribute("href"), base + "WindBridge05-offline.zip");
  assert.equal(await page.locator("#toolsSource").getAttribute("href"), base + "Windows-sources.txt");

  const dialog = page.locator("dialog#wiring:modal");
  const lcd = page.locator("#lcd");
  const paused = await lcd.getAttribute("aria-label");
  await page.locator("#wiringOpen").click();
  await dialog.waitFor();
  assert.ok(await dialog.evaluate(el => el.scrollWidth <= el.clientWidth), "Wiring overflow at " + width);
  const links = dialog.locator('a[href$=".png"][target="_blank"][rel~="noopener"]:visible');
  assert.deepEqual(await links.evaluateAll(items => items.map(a => a.href)),
    sheets.map(name => base + "wiring05/" + name + ".png"));
  const zip = dialog.locator("a#wiringZip[download]");
  await zip.click({trial:true});
  assert.equal(await zip.getAttribute("href"), base + "WindBridge05-wiring.zip");
  await page.keyboard.press("n");
  await page.keyboard.press("ArrowLeft");
  assert.equal(await lcd.getAttribute("aria-label"), paused, "Dialog keys changed the LCD");
  if (width <= 390) await page.locator("#wiringClose").click();
  else await page.keyboard.press("Escape");
  await dialog.waitFor({state:"hidden"});
}

async function test(browser) {
  const page = await browser.newPage({viewport:{width:1366,height:840}});
  page.setDefaultTimeout(5000);
  const errors = [];
  page.on("pageerror", e => errors.push(e.message));
  page.on("console", m => { if (m.type() === "error") errors.push(m.text()); });
  page.on("request", req => { if (!req.url().startsWith("file:")) errors.push(req.url()); });
  await page.addInitScript(() => {
    window.fakes = {opened:0, closed:0, written:0};
    Object.defineProperty(navigator, "serial", {value:{
      async requestPort() {
        return {
          async open(opts) {
            window.fakes.baud = opts.baudRate;
            window.fakes.opened++;
            this.readable = new ReadableStream({start(c) { window.fakeReader = c; }});
          },
          async close() { window.fakes.closed++; },
          get writable() { window.fakes.written++; throw new Error("Not a listener"); }
        };
      }
    }});
  });
  const file = process.argv[2] || path.resolve(__dirname, "../../tools/lcd05/index.html");
  await page.goto(pathToFileURL(path.resolve(file)).href);
  const lcd = () => page.locator("#lcd").getAttribute("aria-label");
  const has = value => page.waitForFunction(text =>
    document.getElementById("lcd").getAttribute("aria-label").includes(text), value);
  const click = s => page.locator(s).click();
  const key = k => page.keyboard.press(k);
  const next = () => click("#knob");
  await has("LIVE");
  assert.equal(await page.evaluate(() => window.fakes.opened), 0);
  await key("p");
  const start = await lcd();
  await key("ArrowLeft");
  await has("359 T");
  await next();
  await has("NAVIGATION");
  assert.match(await lcd(), /REF-COG deg\s+-?\d/);
  await key("ArrowRight");
  await has("000 T");
  await key("n");
  await has("MOTION");
  await key("Space");
  await has("DIAGNOSTICS");
  await next();
  assert.equal((await lcd()).split("\n")[2], start.split("\n")[2]);
  const box = await page.locator("#knob").boundingBox();
  const cx = box.x + box.width / 2, cy = box.y + box.height / 2;
  await page.mouse.move(cx,cy);
  await page.mouse.wheel(0,-100);
  await has("001 T");
  await page.mouse.down();
  await page.mouse.move(cx,cy-30,{steps:4});
  await page.mouse.up();
  await has("016 T");
  assert.match(await lcd(), /APPARENT WIND/);
  await click("#inc");
  await has("017 T");
  await click("#dec");
  await has("016 T");

  if (process.env.LCD_PREVIEW) await captureScreens(page, process.env.LCD_PREVIEW);

  await key("1");
  await click("#pause");
  await page.selectOption("#speed","4");
  await click("#windOn");
  await has("STALE");
  await click("#windOn");
  await has("LIVE");
  await click('[data-channel="usb"]');
  await page.waitForFunction(() => document.querySelector("#stream").textContent.includes("="));
  await click('[data-channel="rx"]');
  await click("#hold");
  const log = await page.locator("#stream").innerText();
  await page.waitForTimeout(450);
  assert.equal(await page.locator("#stream").innerText(),log);
  await click("#hold");
  assert.notEqual(await page.locator("#stream").innerText(),log);
  await click("#reset");
  await has("WIND BRIDGE");
  await click('[data-mode="replay"]');
  await page.fill("#sentences","$WIMWV,65.5,R,7.2,N,A*00\n$SDDPT,3.7,-0.5,50.0*4C");
  await click("#load");
  await has("3.7");
  assert.match(await lcd(),/ANGLE  deg R\s+--/);
  assert.match(await page.locator("#stream").innerText(),/CHECKSUM/);
  await page.setInputFiles("#fileInput",{name:"wind.nmea",mimeType:"text/plain",
    buffer:Buffer.from("$WIMWV,65.5,R,7.2,N,A\r\n")});
  await page.waitForFunction(() => document.querySelector("#logHint").textContent.includes("wind.nmea"));
  await click("#addSum");
  await click("#repeat");
  await click("#load");
  await has("65.5");
  await has("STALE");
  await click('[data-mode="serial"]');
  await click("#connect");
  await page.waitForFunction(() => !!window.fakeReader);
  await page.evaluate(() => {
    for (const part of ["$WIMWV,65.5,", "R,7.2,N,A*10\r", "\n"])
      window.fakeReader.enqueue(new TextEncoder().encode(part));
  });
  await has("65.5");
  await click('[data-mode="demo"]');
  await page.waitForFunction(() => window.fakes.closed === 1);
  assert.deepEqual(await page.evaluate(() => window.fakes),{opened:1,closed:1,written:0,baud:4800});
  await click("#pause");
  for (const width of [1440,1024,768,390,320]) {
    await page.setViewportSize({width,height:860});
    assert.ok(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth), "Overflow at " + width);
    await checkDownloads(page, width);
  }
  assert.deepEqual(errors, []);
  console.log("Passed LCD, knob, shortcuts, demo failures, monitor, log import, mock serial, downloads and viewports.");
}

(async () => {
  const browser = await chromium.launch({headless:true, executablePath:process.env.LCD_BROWSER || undefined});
  try { await test(browser); } finally { await browser.close(); }
})().catch(e => { console.error(e); process.exitCode = 1; });
