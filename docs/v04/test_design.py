"""Run with python -B docs/v04/test_design.py. No Arduino or dependencies."""
import math
import unittest
from zlib import crc32

from storage import active, decode, encode, save_steps
from wind import Wind, delta, elapsed, pgn_fields


class WindTests(unittest.TestCase):
    def test_north_and_port(self):
        self.assertEqual(delta(1, 359), 2)
        self.assertEqual(delta(359, 1), -2)
        w = Wind()
        w.update(0, 0, 359, 3)
        r = w.update(500, 500, 1, 4)
        # Both vectors have the same cosine. Different time weights leave
        # a small negative sine, so the result sits just to port of the bow.
        expected = 360 + math.degrees(math.atan((1 - 2 * math.exp(-0.5))
                                                * math.tan(math.radians(1))))
        self.assertAlmostEqual(r.pair.angle, expected)
        self.assertEqual(r.pair.mps, 4)
        self.assertEqual(r.warnings, ())
        for t in range(1000, 6001, 500):
            self.assertLess(abs(delta(w.update(t, t, 1, 4).pair.angle, 0)), 1)

    def test_offset_once_and_filter_bypass(self):
        w = Wind(offset_deg=10, tau_ms=0)
        self.assertEqual(w.update(0, 0, 10, 3).pair.angle, 0)
        self.assertAlmostEqual(w.update(500, 500, 0, 3).pair.angle, 350)
        remote = Wind(source="listener", offset_deg=10)
        self.assertEqual(remote.update(0, 0, 90, 3).pair.angle, 90)

    def test_elapsed_time_and_rollover(self):
        # With a fixed target and time constant, two half steps equal a full step.
        a, b = Wind(), Wind()
        for w in (a, b):
            w.update(0xfffffe0c, 0xfffffe0c, 0, 4)
        a.update(0, 0, 90, 4)
        x = a.update(500, 500, 90, 4)
        y = b.update(500, 500, 90, 4)
        self.assertAlmostEqual(x.pair.angle, y.pair.angle)
        self.assertAlmostEqual(x.pair.angle, math.degrees(math.atan(math.e - 1)))

    def test_disagreement_then_recovery(self):
        w = Wind()
        w.update(0, 0, 0, 5)
        self.assertEqual(w.update(500, 500, 180, 5).reason, "dispersed")
        self.assertAlmostEqual(w.update(1000, 1000, 180, 5).pair.angle, 180)

    def test_calm_hysteresis_both_sensors(self):
        for source, gate in (("digital", 0.5), ("analog", 0.8)):
            w = Wind(source)
            self.assertIsNotNone(w.update(0, 0, 0, gate).pair)
            self.assertEqual(w.update(500, 500, 40, gate - 0.1).reason, "calm")
            self.assertIsNone(w.update(1000, 1000, 90, gate).pair)
            self.assertEqual(w.update(1500, 1500, 90, gate + 0.1).pair.angle, 90)
        self.assertIsNotNone(Wind(gate_mps=0).update(0, 0, 0, 0).pair)

    def test_invalid_and_stale_reset_history(self):
        w = Wind()
        self.assertIsNone(w.poll(0).pair)
        self.assertEqual(w.update(100, 0, 360, 32.4, skew_ms=200).pair.angle, 0)
        self.assertEqual(w.update(600, 500, 90, 4, skew_ms=201).reason, "skew")
        self.assertEqual(w.update(1050, 1000, 90, 4).pair.angle, 90)
        self.assertIsNone(w.update(1550, 1500, 0, 4, error="crc").pair)
        self.assertEqual(w.update(2000, 2000, 0, 4).pair.angle, 0)
        self.assertEqual(w.update(3500, 3500, 90, 4).pair.angle, 90)
        for angle, speed in ((361, 2), (0, 32.5), (math.nan, 3), (1, math.inf), (1, -1)):
            self.assertEqual(w.update(4000, 4000, angle, speed).reason, "range")
        self.assertIsNone(Wind("analog").update(0, 0, 0, 30.1).pair)
        self.assertEqual(w.update(5500, 4000, 1, 3).reason, "stale")

    def test_warn_without_suppressing_a_gust(self):
        w = Wind()
        w.update(0, 0, 0, 1)
        r = w.update(500, 500, 90, 6)
        self.assertEqual(r.warnings, ("fast_turn", "speed_step"))
        self.assertEqual(r.pair.mps, 6)

    def test_steady_and_suspect_sensors(self):
        for angle, speed, flags in ((0, 3, ()), (0, 5, ("check_vane",)),
                                    (45, 3, ("check_cups",))):
            w = Wind()
            for t in range(0, 60000, 500):
                self.assertFalse(w.update(t, t, 0, 3).warnings)
            r = w.update(60000, 60000, angle, speed)
            self.assertEqual(r.warnings, flags)
            self.assertIsNotNone(r.pair)

    def test_pgn_age_sid_and_repeats(self):
        w = Wind()
        start = 0xffffff80
        for i in range(251):
            t = (start + 500 * i) & 0xffffffff
            w.update(t, t, 90, 5)
            for wait in range(0, 500, 100):
                r = w.poll((t + wait) & 0xffffffff)
                self.assertEqual(pgn_fields(r), (i % 250, 500, 15708, 2))
                self.assertEqual(r.pair.stamp_ms, t)
                self.assertEqual(r.pair.sequence, i)
        self.assertIsNotNone(w.poll(t + 1499).pair)
        self.assertEqual(pgn_fields(w.poll(t + 1500)), (255, 65535, 65535, 2))
        self.assertIsNone(w.poll(t).pair)  # Stays stale through another clock wrap.

    def test_missing_source_and_sid_recovery(self):
        w = Wind("listener")
        self.assertEqual(w.update(100, 100, 90, 5).pair.sid, 0)
        w.update(600, 600, 0, 0, error="invalid_relative")
        for now in range(600, 2100, 100):
            self.assertEqual(pgn_fields(w.poll(now)), (255, 65535, 65535, 2))
        fresh = w.update(2100, 2100, 270, 5)
        self.assertEqual(pgn_fields(fresh), (1, 500, 47124, 2))


class StorageTests(unittest.TestCase):
    initial = (0, 1000, 50, 500)
    edited = (3599, 0, 80, 250)
    blank = (b"\xff" * 32,) * 2

    def test_provisioning_and_validation(self):
        self.assertIsNone(active(*self.blank))
        writes = list(save_steps(self.blank, self.initial))
        self.assertTrue(all(active(*image) is None for image in writes[:-1]))
        self.assertEqual(active(*writes[-1]), 0)
        self.assertEqual(list(save_steps(writes[-1], self.initial)), [])
        for settings in ((3600, 0, 0, 500), (0, 10001, 0, 500), (0, 0, 201, 500),
                         (0, 0, 0, 300)):
            with self.assertRaises(ValueError):
                encode(1, *settings)

    def test_corruption_and_unknown_schema(self):
        a = encode(10, *self.initial)
        b = encode(11, *self.edited)
        for bit in range(256):
            broken = bytearray(b)
            broken[bit // 8] ^= 1 << (bit % 8)
            self.assertEqual(active(a, broken), 0)
        self.assertIsNone(active(a, a))
        self.assertIsNone(active(a, encode(13, *self.edited)))
        future = b[:4] + b"\x02" + b[5:]
        with self.assertRaises(ValueError):
            list(save_steps((a, future), self.edited))
        # Reject a semantically invalid payload even with an intact checksum.
        bad = bytearray(b)
        bad[12:14] = (3600).to_bytes(2, "little")
        bad[27:31] = crc32(bad[:27]).to_bytes(4, "little")
        self.assertIsNone(decode(bad))

    def test_first_save_torn_byte(self):
        before = self.blank
        for step in save_steps(before, self.initial):
            diff = [i for i, (a, b) in enumerate(zip(before[0], step[0])) if a != b]
            self.assertEqual(len(diff), 1)
            for byte in range(256):
                torn = bytearray(step[0])
                torn[diff[0]] = byte
                if active(torn, step[1]) is not None:
                    self.assertEqual(decode(torn), (0,) + self.initial)
            before = step

    def test_power_cut_during_each_byte(self):
        # Model one torn byte at a time, including generation rollover.
        for generation in (256, 0xffffffff):
            old = encode(generation, *self.initial)
            previous = encode(generation - 1, *self.edited)
            new = encode((generation + 1) & 0xffffffff, *self.edited)
            for initial in ((old, previous), (previous, old)):
                before = initial
                for step in save_steps(initial, self.edited):
                    diff = [i for i, (a, b) in enumerate(zip(b"".join(before), b"".join(step)))
                            if a != b]
                    self.assertEqual(len(diff), 1)
                    for byte in range(256):
                        torn = bytearray(b"".join(step))
                        torn[diff[0]] = byte
                        slots = torn[:32], torn[32:]
                        chosen = active(*slots)
                        self.assertIsNotNone(chosen)
                        self.assertIn(slots[chosen], (old, new))
                    before = step
                self.assertEqual(decode(before[active(*before)]), decode(new))


def may_feed(now, window_start, serviced, can_enabled):
    """One 100 ms health decision. A serviced fault counts as progress."""
    required = {"acquisition", "mwv"}
    if can_enabled:
        required.add("gateway")
    return elapsed(now, window_start) >= 100 and required <= serviced


def restart(cause, retry):
    """Return next mode and token. All restarts discard old samples."""
    if cause == "power_on":
        return "wait_for_pair", "available"
    if cause == "watchdog" and retry == "available":
        return "wait_for_pair", "spent"
    if cause == "external" and retry in ("available", "spent"):
        return "wait_for_pair" if retry == "available" else "passive", retry
    return "passive", "spent"


class HealthTests(unittest.TestCase):
    def test_watchdog_restart_budget(self):
        self.assertEqual(restart("power_on", None), ("wait_for_pair", "available"))
        mode, token = restart("watchdog", "available")
        self.assertEqual((mode, token), ("wait_for_pair", "spent"))
        self.assertEqual(restart("watchdog", token), ("passive", "spent"))
        self.assertEqual(restart("external", token), ("passive", "spent"))
        self.assertEqual(restart("watchdog", None)[0], "passive")
        self.assertEqual(restart("ambiguous", "available")[0], "passive")

    def test_service_votes(self):
        # Sensors can time out and the gateway can be offline but still serviced.
        ok = {"acquisition", "mwv", "gateway"}
        self.assertTrue(may_feed(50, 0xffffffce, ok, True))
        self.assertFalse(may_feed(99, 0, ok, True))
        self.assertFalse(may_feed(100, 100, ok, True))
        for missing in ok:
            self.assertFalse(may_feed(100, 0, ok - {missing}, True))
        self.assertTrue(may_feed(100, 0, ok - {"gateway"}, False))


if __name__ == "__main__":
    unittest.main(verbosity=2)
