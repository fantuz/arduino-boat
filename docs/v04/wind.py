"""Proposed v0.4 wind decisions. Host arithmetic only, no board or network."""
from dataclasses import dataclass
from math import atan2, cos, degrees, exp, hypot, isfinite, radians, sin
from typing import Optional


def elapsed(now, then):
    return (now - then) & 0xffffffff


def delta(a, b):
    """Signed shortest distance from b to a, in degrees."""
    return (a - b + 180) % 360 - 180


@dataclass(frozen=True)
class Pair:
    stamp_ms: int
    angle: float
    mps: float
    sid: int
    sequence: int


@dataclass(frozen=True)
class Report:
    reason: str
    pair: Optional[Pair] = None
    warnings: tuple = ()


class Wind:
    """Call update once per completed acquisition. Poll at any output rate."""
    AGE_MS = 1500

    def __init__(self, source="digital", tau_ms=1000, offset_deg=0, gate_mps=None):
        # Listener angles are already relative to the bow.
        limits = {"digital": (32.4, 0.5), "analog": (30.0, 0.8), "listener": (200, 0)}
        self.limit, default = limits[source]
        self.gate = default if gate_mps is None else gate_mps
        if not (0 <= tau_ms <= 10000 and 0 <= self.gate <= 2 and 0 <= offset_deg < 360):
            raise ValueError("Check configuration")
        self.offset = 0 if source == "listener" else offset_deg
        self.source = source
        self.tau = tau_ms
        self.next_sid = 0
        self.next_sequence = 0
        self.reject("startup")

    def reject(self, reason):
        self.last = None
        self.fixed_angle = self.fixed_speed = None
        self.calm = reason == "calm"
        self.result = Report(reason)
        return self.result

    def poll(self, now):
        if self.last and elapsed(now, self.last[0]) >= self.AGE_MS:
            return self.reject("stale")
        return self.result

    def _warnings(self, stamp, angle, speed):
        # Compare unfiltered observations. Repeated quantized values alone are normal.
        flags = []
        if self.last:
            t, old_angle, old_speed = self.last
            dt = elapsed(stamp, t)
            if dt and abs(delta(angle, old_angle)) * 1000 > 120 * dt:
                flags.append("fast_turn")
            if dt and abs(speed - old_speed) * 1000 > 8 * dt:
                flags.append("speed_step")
        if self.source != "listener":
            if self.fixed_angle is None or self.fixed_angle[1] != angle:
                self.fixed_angle = (stamp, angle, speed)
            if self.fixed_speed is None or self.fixed_speed[2] != speed:
                self.fixed_speed = (stamp, angle, speed)
            if (elapsed(stamp, self.fixed_angle[0]) >= 60000
                    and abs(speed - self.fixed_angle[2]) >= 2):
                flags.append("check_vane")
            if (elapsed(stamp, self.fixed_speed[0]) >= 60000
                    and abs(delta(angle, self.fixed_speed[1])) >= 45):
                flags.append("check_cups")
        return tuple(flags)

    def update(self, now, stamp, angle, speed, *, skew_ms=0, error=None):
        # Input adapter already checked framing, CRC/checksum, units and reference.
        if error:
            return self.reject(error)
        if elapsed(now, stamp) >= self.AGE_MS:
            return self.reject("stale")
        if not 0 <= skew_ms <= 200:
            return self.reject("skew")
        if not (isfinite(angle) and isfinite(speed) and 0 <= angle <= 360
                and 0 <= speed <= self.limit):
            return self.reject("range")
        if self.last and elapsed(stamp, self.last[0]) >= self.AGE_MS:
            self.reject("gap")
        if self.gate and speed < self.gate + (0.1 if self.calm else 0):
            return self.reject("calm")

        self.calm = False
        angle = (angle - self.offset) % 360
        warnings = self._warnings(stamp, angle, speed)
        x, y = cos(radians(angle)), sin(radians(angle))
        if self.last and self.tau:
            retained = exp(-elapsed(stamp, self.last[0]) / self.tau)
            x = retained * self.x + (1 - retained) * x
            y = retained * self.y + (1 - retained) * y
        self.x, self.y = x, y
        self.last = (stamp, angle, speed)
        if hypot(x, y) < 0.25:
            # Keep integrating. Publishing the previous direction would be misleading.
            self.result = Report("dispersed", warnings=warnings)
        else:
            direction = degrees(atan2(y, x)) % 360
            pair = Pair(stamp, direction if direction < 360 else 0, speed,
                        self.next_sid, self.next_sequence)
            self.result = Report("valid", pair, warnings)
            self.next_sid = (self.next_sid + 1) % 250
            self.next_sequence = (self.next_sequence + 1) & 0xffffffff
        return self.result


def pgn_fields(report):
    """Logical PGN 130306 fields in wire units. No CAN framing or transmission."""
    if report.pair is None:
        return 255, 65535, 65535, 2
    p = report.pair
    return p.sid, int(p.mps * 100 + 0.5), int(radians(p.angle) * 10000 + 0.5), 2
