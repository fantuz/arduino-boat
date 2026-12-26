// Exercise the extracted ZIP from disk, with browser networking disabled.
"use strict";
const {chromium} = require("playwright");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const {fileURLToPath, pathToFileURL} = require("node:url");

async function test(browser, file) {
  const entry = pathToFileURL(file);
  const local = name => new URL(name, entry).href;
  const context = await browser.newContext({
    offline:true, serviceWorkers:"block", viewport:{width:360,height:660}
  });
  context.setDefaultTimeout(8000);
  const errors = [];
  context.on("request", req => { if (!req.url().startsWith("file:")) errors.push(req.url()); });
  const page = await context.newPage();
  page.on("pageerror", err => errors.push(err.message));
  await page.goto(entry.href);
  await page.waitForFunction(() => document.getElementById("lcd").getAttribute("aria-label").includes("LIVE"));
  await page.locator("#pause").click();
  const paused = await page.locator("#lcd").getAttribute("aria-label");
  const href = selector => page.locator(selector).evaluate(a => a.href);
  assert.equal(await href("header a[href$='lcd05.png']:visible"), local("lcd05.png"));
  assert.equal(await href("footer a:visible"), local("Arduino/START.html"));
  assert.equal(await href("#wiringPdf:visible"), local("wiring05/windbridge05.pdf"));
  await page.locator("#wiringOpen").click();
  assert.equal(await href("#wiring a[href$='wiring05.html']:visible"), local("wiring05.html"));
  assert.equal(await page.locator("a[href$='.zip']").count(), 0);
  const links = page.locator(".sheets a[target='_blank'][rel~='noopener']:visible");
  const sheets = ["ports","lcd","controls","motion","digital","analog","manual",
    "manual-analog","nmea","can","bench","checklist"];
  assert.deepEqual(await links.evaluateAll(items => items.map(a => a.href)),
    sheets.map(name => local("wiring05/" + name + ".png")));

  for (const url of await page.locator("a[href]").evaluateAll(items => items.map(a => a.href))) {
    assert.ok(url.startsWith(local("./")), "Link outside the extracted folder: " + url);
    assert.ok(fs.statSync(fileURLToPath(url)).isFile(), url);
  }
  // Headless browsers may download PDFs instead of opening a viewer.
  const pdf = fs.readFileSync(new URL("wiring05/windbridge05.pdf", entry));
  assert.equal(pdf.toString("ascii", 0, 5), "%PDF-");

  const [guide] = await Promise.all([
    page.waitForEvent("popup"), page.locator('#wiring a[href="wiring05.html"]').click()
  ]);
  await guide.waitForFunction(() => document.images[0]?.naturalWidth === 2400);
  const resources = await guide.locator("a[href],img[src]").evaluateAll(items =>
    items.map(el => el.href || el.src));
  assert.deepEqual(new Set(resources), new Set([...sheets.map(name => local("wiring05/" + name + ".png")),
    local("wiring05/windbridge05.pdf")]));
  await guide.close();
  const [sheet] = await Promise.all([page.waitForEvent("popup"), links.last().click()]);
  await sheet.waitForFunction(() => document.images[0]?.naturalWidth === 2400);
  assert.equal(sheet.url(), local("wiring05/checklist.png"));
  await sheet.close();
  await page.locator("#wiringClose").click();
  const [build] = await Promise.all([page.waitForEvent("popup"), page.locator("footer a").click()]);
  await build.locator("h1").waitFor();
  assert.match(await build.locator("main").innerText(), /WindBridge05\/WindBridge05\.ino/);
  assert.match(await build.locator("main").innerText(), /Compile\.cmd listener/);
  assert.match(await build.locator("main").innerText(), /Upload\.cmd test listener/);
  assert.match(await build.locator("main").innerText(), /UPLOAD COM7/);
  assert.match(await build.locator("main").innerText(), /C:\\WindBridge05/);
  assert.equal(await build.locator('nav a[href="BENCH.md"]').evaluate(a => a.href), local("Arduino/BENCH.md"));
  const benchUrl = new URL("Arduino/BENCH.md", entry);
  const benchText = fs.readFileSync(benchUrl, "utf8");
  assert.match(benchText, /Staged physical acceptance/);
  const benchTargets = [...benchText.matchAll(/\]\(([^)]+)\)/g)].map(match => match[1]);
  assert.deepEqual(new Set(benchTargets), new Set(["START.html", "../wiring05.html",
    "../wiring05/windbridge05.pdf", "../wiring05/checklist.png", "START.html#backup",
    "WindBridge05/Pins.h"]));
  for (const target of benchTargets) {
    const url = new URL(target, benchUrl);
    url.hash = "";
    assert.ok(fs.statSync(fileURLToPath(url)).isFile(), "Missing bench resource: " + target);
  }
  assert.match(await build.locator("#backup").innerText(), /EEPROM/);
  assert.equal(await build.locator('aside a[href="#recovery"]').count(), 1);
  assert.equal(await build.locator("#recovery").innerText(), "If the upload fails");
  assert.equal(await build.locator('a[href="#history"]').innerText(), "operation.log");
  assert.equal(await build.locator("#history").innerText(), "Read the operation log");
  for (const text of ["BACKUP COM7", "RESTORE COM7", "Restore.cmd check", "WindBridge-Backups",
    "before-upload", "END exit=0", "If backup verification fails", "Previous firmware and EEPROM restored and verified",
    "Automatic restore unconfirmed", "Upload verified, restart unconfirmed"]) {
    assert.ok((await build.locator("main").innerText()).includes(text));
  }
  for (const name of ["Compile.cmd", "Upload.cmd", "Backup.cmd", "Restore.cmd",
    "Windows/Recovery/MegaRecovery.exe", "Windows/arduino-cli.exe", "Windows/SOURCES.txt",
    "Drivers/Arduino/arduino.inf", "Drivers/Arduino/genuino.inf", "Drivers/WCH/CH341SER.EXE"]) {
    assert.ok(fs.statSync(new URL(name, entry)).size > 0, name);
  }
  for (const url of await build.locator("a[href]").evaluateAll(items => items.map(a => a.href))) {
    assert.ok(url.startsWith(local("./")), "Nonlocal build guide link: " + url);
    assert.ok(fs.statSync(fileURLToPath(url)).isFile(), url);
  }
  await build.close();
  assert.equal(page.url(), entry.href);
  assert.equal(await page.locator("#lcd").getAttribute("aria-label"), paused);
  assert.deepEqual(errors, []);
  console.log("Verified offline simulator, LCD preview, wiring and build guides, 12 diagrams and PDF.");
}

(async () => {
  const browser = await chromium.launch({headless:true, executablePath:process.env.LCD_BROWSER || undefined});
  try { await test(browser, process.argv[2]); } finally { await browser.close(); }
})().catch(e => { console.error(e); process.exitCode = 1; });
