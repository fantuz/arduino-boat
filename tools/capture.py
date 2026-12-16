"""Record the Mega's USB Capture stream and summarize timing without payloads."""

import argparse
from collections import Counter, defaultdict, deque
import math
import os
import re
from statistics import median
import time


SENTENCE = re.compile(rb"\$([A-Z]{5}),([\x20-\x29\x2b-\x7e]*)\*(..)\r\n")
NUMBER = re.compile(r"[0-9]+(?:\.[0-9]+)?")
TO_MPS = {"M": 1, "N": 1852 / 3600, "K": 1 / 3.6}


class Summary:
    def __init__(self):
        self.line = bytearray()
        self.malformed = self.bad_checksum = 0
        self.sentences = Counter()
        self.mwv = Counter()
        self.valid = Counter()
        self.last = {}
        self.gaps = defaultdict(lambda: deque(maxlen=512))
        self.peak = Counter()

    def feed(self, data, now):
        for b in data:
            if b == ord("$"):
                if self.line:
                    self.malformed += 1
                self.line = bytearray(b"$")
            elif self.line:
                self.line.append(b)
                if b == 10:
                    self._parse(now)
                    self.line.clear()
                elif len(self.line) >= 82:
                    self.malformed += 1
                    self.line.clear()

    def _parse(self, now):
        match = SENTENCE.fullmatch(self.line)
        if not match:
            self.malformed += 1
            return
        name, fields, expected = match.groups()
        checksum = 0
        for b in self.line[1:-5]:
            checksum ^= b
        if expected.upper() != b"%02X" % checksum:
            self.bad_checksum += 1
            return
        name = name.decode("ascii")
        if name not in self.sentences and len(self.sentences) >= 128:
            name = "other"
        self.sentences[name] += 1
        if name.startswith("P") or not name.endswith("MWV"):
            return
        parts = fields.decode("ascii").split(",")
        if len(parts) != 5:
            self.malformed += 1
            return
        angle, ref, speed, unit, status = parts
        talker = name[:2]
        ref = ref if ref in ("R", "T") else "?"
        status = status if status in ("A", "V") else "?"
        unit = unit if unit in TO_MPS else "?"
        self.mwv[talker, ref, status, unit] += 1
        if (ref != "R" or status != "A" or unit == "?" or
                not NUMBER.fullmatch(angle) or not NUMBER.fullmatch(speed) or
                float(angle) > 360 or float(speed) * TO_MPS[unit] > 200):
            return
        self.valid[talker] += 1
        if talker in self.last:
            gap_ms = (now - self.last[talker]) * 1000
            self.gaps[talker].append(gap_ms)
            self.peak[talker] = max(self.peak[talker], gap_ms)
        self.last[talker] = now

    def report(self):
        print(f"bad_checksum={self.bad_checksum} malformed={self.malformed} "
              f"partial_at_end={int(bool(self.line))}")
        for name, count in sorted(self.sentences.items()):
            print(f"{name} count={count}")
        for (talker, ref, status, unit), count in sorted(self.mwv.items()):
            print(f"{talker} MWV ref={ref} status={status} unit={unit} count={count}")
        for talker, count in sorted(self.valid.items()):
            gaps = self.gaps[talker]
            timing = (f"p50_ms={median(gaps):.1f} max_ms={self.peak[talker]:.1f}"
                      if gaps else "insufficient intervals")
            print(f"{talker} valid_R={count} USB arrivals {timing}")


def capture(port, output, seconds):
    stats = Summary()
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        chunk = port.read(min(256, port.in_waiting or 1))
        now = time.monotonic()
        if chunk:
            output.write(chunk)
            stats.feed(chunk, now)
    return stats


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", required=True, help="Mega USB port, e.g. COM7")
    parser.add_argument("--baud", type=int, default=115200, help="USB baud (default 115200)")
    parser.add_argument("--seconds", type=float, default=60, help="duration (default 60)")
    parser.add_argument("--output", required=True, help="new private binary file")
    args = parser.parse_args(argv)
    if args.baud <= 0 or not math.isfinite(args.seconds) or args.seconds <= 0:
        parser.error("baud and duration must be positive and finite")
    try:
        import serial
    except ImportError:
        parser.error("install pyserial with python -m pip install pyserial")
    try:
        with open(args.output, "xb", opener=lambda p, f: os.open(p, f, 0o600)) as output:
            with serial.Serial(args.port, args.baud, timeout=0.05) as port:
                stats = capture(port, output, args.seconds)
    except OSError as exc:
        parser.error(str(exc))
    stats.report()


if __name__ == "__main__":
    main()
