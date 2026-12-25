(() => {
  "use strict";
  const $ = id => document.getElementById(id);
  const all = selector => Array.from(document.querySelectorAll(selector));
  const pages = all(".pages button");
  const modes = all("[data-mode]");
  const channels = all("[data-channel]");
  const ctx = $("lcd").getContext("2d", {alpha:false});
  const words = ["", "USED", "IGNORED", "VOID", "MALFORMED", "CHECKSUM"];
  const hints = {
    sail:"Sailing near north with a synthetic waypoint.",
    bow:"Wind crosses 359° to 0° and back every few seconds.",
    loss:"Depth drops at 6 s, wind at 13 s and GPS track at 19 s. Each feed recovers."
  };
  const simulated = "Synthetic data · No hardware connected";
  const serialReady = ReceiverPort.supported();
  const historic = {rx:[], usb:[]};
  const knob = $("knob");
  let instrument, source = "demo", channel = "rx", replay = null;
  let held = false, dirty = true, paused = false, finished = false, lastRx = -2000;
  let clock = performance.now(), fraction = 0, connection = "off";
  let activeFile = 0;

  function time(ms) {
    const total = Math.floor(ms / 1000);
    const pad = n => String(n).padStart(2, "0");
    return (total >= 3600 ? pad(Math.floor(total / 3600)) + ":" : "") +
      pad(Math.floor(total / 60) % 60) + ":" + pad(total % 60);
  }

  function report(kind, ms, text, code) {
    if (kind === "rx") lastRx = ms;
    const log = historic[kind];
    log.unshift({ms, text, code});
    if (log.length > 4) log.pop();
    dirty = true;
  }

  function monitor() {
    if (!dirty || held) return;
    dirty = false;
    const stream = $("stream");
    const left = stream.scrollLeft;
    stream.replaceChildren();
    for (const entry of historic[channel]) {
      const row = document.createElement("div");
      row.className = "record";
      const stamp = document.createElement("time");
      stamp.textContent = time(entry.ms) + "." + String(entry.ms % 1000).padStart(3, "0");
      const message = document.createElement("div");
      const tag = document.createElement("span");
      const pos = entry.text.indexOf(channel === "rx" ? "," : "=");
      const n = pos > 0 && pos < 19 ? pos : 0;
      tag.textContent = entry.text.slice(0, n);
      message.append(tag, entry.text.slice(n));
      const status = document.createElement("b");
      status.textContent = words[entry.code];
      status.dataset.code = entry.code;
      row.append(stamp, message, status);
      stream.append(row);
    }
    stream.scrollLeft = left;
    if (!historic[channel].length) {
      stream.textContent = channel === "rx" ? "Waiting for NMEA input…" : "Waiting for the next USB report…";
    }
    $("accepted").textContent = instrument.received + " used";
    $("rejected").textContent = instrument.errors + (instrument.errors === 1 ? " error" : " errors");
    $("rejected").classList.toggle("bad", instrument.errors > 0);
  }

  function paint() {
    if (instrument.dirty) {
      $("lcd").setAttribute("aria-label", instrument.rows.map(s => s.trim()).join("\n"));
      instrument.dirty = false;
    }
    const elapsed = time(instrument.elapsed);
    if ($("elapsed").textContent !== elapsed) $("elapsed").textContent = elapsed;
    $("led").classList.toggle("live", instrument.elapsed - lastRx < 1100);
    if (instrument.end && !finished) {
      $("logHint").textContent = "Replay finished. The clock continues so old readings can expire.";
      finished = true;
    }
    monitor();
  }

  function updateKnob() {
    const ref = instrument.device.reference();
    $("ref").textContent = ref < 0 ? "–––°" : String(ref).padStart(3, "0") + "°";
    for (const part of all("#rotor,.needle"))
      part.style.transform = "rotate(" + Math.max(0, ref) + "deg)";
    pages.forEach((button, i) => button.setAttribute("aria-pressed", i === instrument.device.page()));
  }

  function control(steps = 0, page = -2) {
    instrument.device.control(steps, page);
    updateKnob();
    paint();
  }

  function hold(value) {
    held = value;
    $("hold").textContent = held ? "Resume" : "Hold";
    $("hold").setAttribute("aria-pressed", held);
    dirty = true;
    monitor();
  }

  function pause(value) {
    paused = value;
    $("pause").querySelector("span").textContent = paused ? "Play" : "Pause";
    $("pause").querySelector("use").setAttribute("href", paused ? "#playIcon" : "#pauseIcon");
    clock = performance.now();
  }

  function boot(keepControls = true) {
    const prevPage = keepControls ? instrument.device.page() : 0;
    const prevRef = keepControls ? instrument.device.reference() : -1;
    const enabled = {};
    for (const key of ["imu", "wind", "gps", "depth"]) {
      enabled[key] = source === "demo" && $(key + "On").checked;
    }
    lastRx = -2000;
    historic.rx.length = historic.usb.length = 0;
    finished = false;
    fraction = 0;
    instrument = new Instrument(ctx, report, source, enabled, $("scenario").value, replay);
    // Populate the first frame of an autonomous demo before showing the LCD.
    if (source === "demo") instrument.advance(630);
    // Zero can mean an explicitly selected 000° reference. Preserve it
    // across source changes, including its distinction from a fresh boot.
    let steps = 0;
    if (prevRef === 0) {
      instrument.device.control(1, -2);
      steps = -1;
    } else if (prevRef > 0) steps = prevRef > 180 ? prevRef - 360 : prevRef;
    instrument.device.control(steps, prevPage);
    updateKnob();
    hold(false);
    const waiting = source === "replay" && !replay;
    $("pause").disabled = waiting;
    pause(waiting);
    paint();
  }

  function frame(now) {
    if (!paused) {
      // Avoid a catch-up storm after returning from a suspended background tab.
      const delta = Math.max(0, now - clock);
      fraction += Math.min(source === "serial" ? 5000 : 250, delta) *
        (source === "serial" ? 1 : Number($("speed").value));
      const ms = Math.floor(fraction);
      instrument.advance(ms);
      fraction -= ms;
      paint();
    }
    clock = now;
    requestAnimationFrame(frame);
  }

  pages.forEach((button, i) => button.onclick = () => control(0, i));
  $("dec").onclick = () => control(-1);
  $("inc").onclick = () => control(1);
  $("help").onclick = () => $("guide").showModal();
  $("dismiss").onclick = () => $("guide").close();
  $("wiringOpen").onclick = () => $("wiring").showModal();
  $("wiringClose").onclick = () => $("wiring").close();
  $("hold").onclick = () => hold(!held);
  $("pause").onclick = () => pause(!paused);
  $("reset").onclick = () => {
    if (source === "demo") for (const el of all(".signals input")) el.checked = true;
    if (source === "replay" && replay) $("logHint").textContent = "Replaying at 4800 baud.";
    $("speed").value = "1";
    boot(false);
  };
  channels.forEach(button => button.onclick = () => {
    channel = button.dataset.channel;
    channels.forEach(el => el.setAttribute("aria-pressed", el === button));
    hold(false);
  });

  // A click is a switch press. A drag is one degree of rotation per degree
  // of arc on the rim, with a vertical precision mode near the center.
  let drag = null, moved = false;
  knob.onpointerdown = event => {
    if (event.button !== 0 || drag) return;
    const box = knob.getBoundingClientRect();
    const x = box.left + box.width / 2, y = box.top + box.height / 2;
    const dx = event.clientX - x, dy = event.clientY - y;
    moved = false;
    drag = {id:event.pointerId, x, y, startX:event.clientX, startY:event.clientY,
      angle:Math.atan2(dy,dx), vertical:Math.hypot(dx,dy) < box.width*.27, turn:0, steps:0};
    knob.setPointerCapture(event.pointerId);
  };
  knob.onpointermove = event => {
    if (!drag || drag.id !== event.pointerId) return;
    const d = drag;
    const dx = event.clientX - d.startX, dy = event.clientY - d.startY;
    if (!moved && Math.hypot(dx,dy) < 4) return;
    moved = true;
    if (d.vertical) d.turn = (dx - dy) * .5;
    else {
      const angle = Math.atan2(event.clientY - d.y, event.clientX - d.x);
      d.turn += ((angle - d.angle) * 180 / Math.PI + 540) % 360 - 180;
      d.angle = angle;
    }
    const steps = Math.round(d.turn);
    if (steps !== d.steps) control(steps - d.steps);
    d.steps = steps;
  };
  knob.onlostpointercapture = () => { drag = null; };
  knob.onclick = event => {
    if (!moved || !event.detail) control(0, -1);
    moved = false;
  };
  knob.addEventListener("wheel", event => {
    event.preventDefault();
    if (event.deltaY) control(-Math.sign(event.deltaY) * (event.shiftKey ? 10 : 1));
  }, {passive:false});
  document.addEventListener("keydown", event => {
    if (event.altKey || event.ctrlKey || event.metaKey || document.querySelector("dialog[open]") ||
        event.target.matches("textarea,select,input,a,[contenteditable]")) return;
    if (event.key === "ArrowLeft" || event.key === "ArrowRight")
      control((event.key === "ArrowRight" ? 1 : -1) * (event.shiftKey ? 10 : 1));
    else if (event.key.toLowerCase() === "n" || (event.key === " " && !event.target.matches("button"))) {
      if (!event.repeat) control(0, -1);
    } else if (/^[1-4]$/.test(event.key)) control(0, Number(event.key)-1);
    else if (event.key.toLowerCase() === "p" && source !== "serial" && !$("pause").disabled) {
      if (!event.repeat) pause(!paused);
    } else return;
    event.preventDefault();
  });

  $("scenario").onchange = () => {
    $("scenarioHint").textContent = hints[$("scenario").value];
    boot();
  };
  for (const key of ["imu", "wind", "gps", "depth"]) {
    $(key + "On").onchange = event => { instrument.enabled[key] = event.target.checked; };
  }

  $("sentences").value = Feeds.batch("sail", 0).join("\n");
  $("choose").onclick = () => $("fileInput").click();
  $("fileInput").onchange = async event => {
    const file = event.target.files[0];
    if (!file) return;
    const loadID = ++activeFile;
    event.target.value = "";
    if (file.size > 2097152) {
      $("logHint").textContent = "Choose a log up to 2 MiB.";
      return;
    }
    try {
      const contents = await file.text();
      if (loadID !== activeFile) return;
      $("sentences").value = contents;
      $("logHint").textContent = file.name + " loaded locally. Press Run replay.";
    } catch {
      $("logHint").textContent = "Could not read this file.";
    }
  };
  $("sentences").oninput = () => { activeFile++; };
  $("load").onclick = () => {
    try {
      const data = replayBytes($("sentences").value, $("repeat").checked, $("addSum").checked);
      replay = data;
      $("logHint").textContent = data.loop ? "Looping at 4800 baud." : "Replaying once at 4800 baud.";
      boot();
    } catch (error) {
      $("logHint").textContent = error.message;
    }
  };

  function portState(state, message) {
    connection = state;
    $("connect").disabled = !serialReady || state === "opening" || state === "closing";
    $("connect").querySelector("span").textContent = state === "on" ? "Disconnect" :
      state === "opening" ? "Connecting…" : "Choose port";
    $("portHint").textContent = message;
    if (source === "serial")
      $("sourceLabel").textContent = state === "on" ? "Serial input · Receive only" : "Serial input · Disconnected";
  }

  const port = new ReceiverPort(bytes => {
    if (source === "serial" && !instrument.serial(bytes))
      closePort("Input buffer full. Reconnect with this tab in the foreground.");
  }, error => portState("off", error ? "Disconnected. " + error.message : "Port closed."));

  async function closePort(note) {
    portState("closing", "Disconnecting…");
    await port.disconnect();
    portState("off", note || "Port closed.");
  }

  $("connect").onclick = async () => {
    if (connection === "on") return closePort();
    if (connection !== "off") return;
    portState("opening", "Waiting for port selection…");
    boot();
    try {
      await port.connect();
      if (connection === "opening") portState("on", "Connected. Listening for checksummed CRLF sentences.");
    } catch (error) {
      if (connection === "opening") portState("off", "No port opened. " + error.message);
    }
  };
  window.addEventListener("pagehide", () => { if (connection !== "off") closePort(); });
  modes.forEach(button => button.onclick = () => {
    const mode = button.dataset.mode;
    if (mode === source) return;
    if (source === "serial" && connection !== "off") closePort();
    source = mode;
    for (const el of modes) {
      $(el.dataset.mode).hidden = el !== button;
      el.setAttribute("aria-pressed", el === button);
    }
    $("transport").hidden = mode === "serial";
    $("sourceLabel").textContent = mode === "demo" ? simulated :
      mode === "serial" ? "Serial input · Disconnected" : "Local replay · No hardware connected";
    if (mode === "replay") {
      replay = null;
      $("logHint").textContent = "Edit the sample or open a log, then press Run replay.";
    }
    boot();
  });
  portState("off", serialReady ? "No port open. Select only a dedicated listener." :
    "Web Serial is unavailable here. Use desktop Chrome or Edge, or replay a log.");
  try {
    boot(false);
    requestAnimationFrame(frame);
  } catch (error) {
    $("error").hidden = false;
    $("error").textContent = "Could not start the sketch. Open the complete simulator in a current desktop browser. " + error.message;
    throw error;
  }
})();
