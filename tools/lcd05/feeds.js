// Synthetic RX3 inputs. Each 500 ms slot fits 240 bytes at 4800 baud 8N1,
// including the CRLF that the receiving simulator appends to each line.
const Feeds = (() => {
  "use strict";
  const {sin, cos, PI} = Math;
  const rad = PI / 180;
  const two = n => String(n).padStart(2, "0");
  const wrap = d => ((d % 360) + 360) % 360;
  const angle = d => wrap(Math.round(d * 10) / 10).toFixed(1);

  function sentence(body) {
    let sum = 0;
    for (let i = 0; i < body.length; i++) sum ^= body.charCodeAt(i);
    return "$" + body + "*" + sum.toString(16).toUpperCase().padStart(2, "0");
  }

  function utc(seconds) {
    return two((12 + Math.floor(seconds / 3600)) % 24) +
      two(Math.floor(seconds / 60) % 60) + two(Math.floor(seconds) % 60);
  }

  // A small circle starting at the equator and prime meridian. Vary the
  // progress along it so position, speed and course stay consistent.
  const start = -2 * rad;
  const rate = 2 * PI / 720;
  const radiusNm = 6.2 / (3600 * rate);
  const course = t => start + rate * (t + 1.5 * sin(t / 12));
  const speed = t => 6.2 * (1 + 0.125 * cos(t / 12));

  function position(c) {
    const north = radiusNm * (sin(c) - sin(start));
    const east = radiusNm * (cos(start) - cos(c));
    const minutes = x => Math.abs(x).toFixed(4).padStart(7, "0");
    return `00${minutes(north)},${north < 0 ? "S" : "N"},000${minutes(east)},${east < 0 ? "W" : "E"}`;
  }

  // Match tools/panel05.py, including the void RMC preceding the GPS gap.
  function loss(tick) {
    const t = Math.floor(tick / 2);
    const phase = t % 30;
    const out = [];
    if (tick % 2) {
      out.push(`GPGGA,${utc(t)},0000.000,N,00000.000,E,1,08,1.0,17.2,M,0.0,M,,`);
    } else {
      const status = phase === 19 ? "V" : "A";
      if (phase < 20 || phase >= 25)
        out.push(`GNRMC,${utc(t)},${status},0000.000,N,00000.000,E,10.0,090.0,010101,,,A`);
      if (phase < 6 || phase >= 12) out.push("SDDPT,3.7,-0.5,50.0");
    }
    if (phase < 13 || phase >= 17) out.push(`WIMWV,${(350 + tick * 2) % 360}.0,R,7.2,N,A`);
    return out.map(sentence);
  }

  function batch(mode, tick) {
    if (mode === "loss") return loss(tick);
    const t = tick / 2;
    const out = [];
    if (tick % 2 === 0) {
      const c = course(t);
      const fix = position(c);
      const depth = 8.7 + 2.1 * sin(t / 18) + 0.3 * sin(t);
      const elevation = 2.1 + 0.4 * sin(0.9 * t);
      const sats = 10 + Math.round(2 * sin(t / 28));
      out.push(`GNRMC,${utc(t)},A,${fix},${speed(t).toFixed(1)},${angle(c / rad)},010101,,,A`);
      out.push(`SDDPT,${depth.toFixed(1)},-0.5,50.0`);
      out.push(`GPGGA,${utc(t)},${fix},1,${two(sats)},0.9,${elevation.toFixed(1)},M,0.0,M,,`);
    }
    const awa = mode === "bow" ? 6 * sin(PI * (t - 3) / 9) :
      35 + 8 * sin(t / 7) + 2 * sin(1.1 * t);
    const aws = 12.6 + 2.8 * sin(t / 9) + 0.6 * sin(1.4 * t);
    out.push(`WIMWV,${angle(awa)},R,${aws.toFixed(1)},N,A`);
    return out.map(sentence);
  }

  // Separate synthetic IMU, independent of missing RX3 sentences. Gyro Z
  // follows the derivative of the simulated heading across north.
  function attitude(t) {
    return {
      roll: 7 + 4.5 * sin(0.85 * t) + 0.8 * sin(1.6 * t),
      pitch: 1.2 + 2.4 * sin(1.15 * t + 0.4),
      heading: wrap(course(t) / rad - 4.5 + 2 * sin(0.65 * t)),
      gyroZ: rate / rad * speed(t) / 6.2 + 1.3 * cos(0.65 * t)
    };
  }

  return {sentence, batch, attitude};
})();
