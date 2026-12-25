// One module instance per power cycle. No port, network or file access here.
class Instrument {
  constructor(display, report, source, enabled, scenario, replay) {
    this.elapsed = 0;
    this.source = source;
    this.enabled = enabled;
    this.scenario = scenario;
    this.replay = replay;
    this.report = report;
    this.end = false;
    this.queue = [];
    this.cursor = this.nextSlot = this.tick = this.credit = 0;
    this.frame = "";
    this.pending = 0;
    this.received = this.errors = 0;
    this.rows = [];
    this.dirty = false;
    const memory = () => new Uint8Array(this.device.memory.buffer);
    const rgb = color => "#" + color.toString(16).padStart(6, "0");
    const panel = {
      usb: (p, length) => {
        const text = String.fromCharCode(...memory().subarray(p, p + length));
        report("usb", this.elapsed, text.trim(), 0);
      },
      rect: (x, y, w, h, color) => {
        if (w === 480) this.rows = Array(9).fill(" ".repeat(28));
        display.fillStyle = rgb(color);
        display.fillRect(x, y, w, h);
        this.dirty = true;
      },
      print: (p, x, y, color) => {
        const buf = memory();
        let text = "";
        while (buf[p]) text += String.fromCharCode(buf[p++]);
        PanelFont.draw(display, text, x, y, rgb(color));
        const i = y === 12 ? 0 : y === 291 ? 8 : 1 + (y - 52) / 34;
        const col = (x - 16) / 16;
        this.rows[i] = this.rows[i].slice(0, col) + text + this.rows[i].slice(col + text.length);
        this.dirty = true;
      }
    };
    this.device = new WebAssembly.Instance(Firmware, {panel}).exports;
    this.device._initialize();
    this.motion();
    this.device.start(source === "demo" && scenario !== "loss");
  }

  motion() {
    const a = Feeds.attitude(this.elapsed / 1000);
    this.device.imu(this.enabled.imu, a.roll, a.pitch, a.heading, a.gyroZ);
  }

  // Serial sessions deliver arbitrary chunks. Preserve CR/LF exactly and
  // bound the pending data if the browser suspends a background tab.
  serial(bytes) {
    const waiting = this.queue.length - this.cursor;
    if (waiting + bytes.length > 4800) return false;
    this.queue = this.queue.slice(this.cursor).concat(Array.from(bytes));
    this.cursor = 0;
    return true;
  }

  prepare() {
    if (this.source === "demo") {
      const lines = Feeds.batch(this.scenario, this.tick++).filter(line => {
        const type = line.slice(3, 6);
        return type === "MWV" ? this.enabled.wind : type === "DPT" ? this.enabled.depth : this.enabled.gps;
      });
      this.queue = new TextEncoder().encode(lines.map(line => line + "\r\n").join(""));
      this.nextSlot += 500;
      this.cursor = 0;
    } else if (this.source === "replay" && this.replay && !this.end) {
      if (this.tick && !this.replay.loop) {
        this.end = true;
        return;
      }
      this.queue = this.replay.bytes;
      this.cursor = 0;
      this.tick++;
      this.nextSlot += Math.max(1000, Math.ceil(this.queue.length * 1000 / 480));
    }
  }

  inspect(byte, code) {
    if (byte === 36) {
      if (this.frame) this.log(this.pending || 4);
      this.frame = "$";
      this.pending = 0;
      return;
    }
    if (!this.frame) return;
    if (code > 2) this.pending = code;
    if (byte === 10) this.log(this.pending || code || 4);
    else if (byte !== 13 && this.frame.length < 84)
      this.frame += byte < 32 || byte > 126 ? "?" : String.fromCharCode(byte);
  }

  log(code) {
    if (code === 1) ++this.received;
    if (code >= 4) ++this.errors;
    this.report("rx", this.elapsed, this.frame, code);
    this.frame = "";
    this.pending = 0;
  }

  advance(ms) {
    for (let i = 0; i < ms; i++) {
      if (this.elapsed % 50 === 0) this.motion();
      if (this.source !== "serial" && !this.end && this.elapsed >= this.nextSlot && this.cursor === this.queue.length)
        this.prepare();
      let byte = -1;
      if (this.cursor < this.queue.length) {
        // 8N1 at 4800 baud is 480 bytes/s. No credit during idle time.
        this.credit += 480;
        if (this.credit >= 1000) {
          byte = this.queue[this.cursor++];
          this.credit -= 1000;
          if (this.cursor === this.queue.length) this.credit = 0;
        }
      }
      ++this.elapsed;
      const code = this.device.step(byte);
      if (byte !== -1) this.inspect(byte, code);
    }
  }
}

function replayBytes(text, loop, addChecksums) {
  if (text.length > 2097152) throw new Error("Choose a log up to 2 MiB.");
  const lines = text.split(/\r\n?|\n/).filter(line => line.trim().length > 0);
  if (!lines.length) throw new Error("Paste NMEA sentences or open a log first.");
  const frames = lines.map(line => {
    const offset = line.indexOf("$");
    if (offset < 0) return "";
    const input = line.slice(offset);
    const data = addChecksums && !input.includes("*") ? Feeds.sentence(input.slice(1)) : input;
    return data + "\r\n";
  }).join("");
  if (!frames.length) throw new Error("No sentences beginning with $ were found.");
  return {bytes: new TextEncoder().encode(frames), loop};
}
