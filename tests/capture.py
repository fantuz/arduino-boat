"""Offline USB capture tests. No serial device or pyserial required."""

from contextlib import nullcontext, redirect_stderr, redirect_stdout
import io
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import Mock, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from tools import capture


def sentence(body):
    checksum = 0
    for b in body:
        checksum ^= b
    return b"$%s*%02X\r\n" % (body, checksum)


WIND = b"$WIMWV,65.5,R,7.2,N,A*10\r\n"


class FakePort:
    def __init__(self, events):
        self.events = iter(events)
        self.now = 0
        self.pending = b""

    @property
    def in_waiting(self):
        return len(self.pending)

    def read(self, size):
        if not self.pending:
            self.now, self.pending = next(self.events)
        data, self.pending = self.pending[:size], self.pending[size:]
        return data


class CaptureTests(unittest.TestCase):
    def test_usb_arrivals_and_exact_bytes(self):
        ii = sentence(b"IIMWV,360,R,10,M,A")
        events = [
            (0.1, b"\xffnoise" + WIND[:-1]),
            (0.25, b"\n" + sentence(b"GPRMC,PRIVATE")),
            (0.3, ii + sentence(b"IIVPW,1.0,N,1.9,M")),
            (0.4, sentence(b"WIMWV,,R,,N,V") + WIND.replace(b"*10", b"*11")),
            (0.5, sentence(b"WIMWV,123,T,1.0,K,A")),
            (0.75, WIND),
            (1.3, ii),
            (2.25, WIND + b"$partial"),
            (3, b""),
        ]
        port, output, report = FakePort(events), io.BytesIO(), io.StringIO()
        with patch.object(capture.time, "monotonic", lambda: port.now):
            stats = capture.capture(port, output, 3)
        with redirect_stdout(report):
            stats.report()
        self.assertEqual(output.getvalue(), b"".join(data for _, data in events))
        text = report.getvalue()
        self.assertNotIn("PRIVATE", text)
        self.assertNotIn("65.5", text)
        self.assertIn("bad_checksum=1 malformed=0 partial_at_end=1", text)
        self.assertIn("IIVPW count=1", text)
        self.assertIn("GPRMC count=1", text)
        self.assertIn("WI MWV ref=R status=V unit=N count=1", text)
        self.assertIn("WI MWV ref=T status=A unit=K count=1", text)
        self.assertIn("WI valid_R=3 USB arrivals p50_ms=1000.0 max_ms=1500.0", text)
        self.assertIn("II valid_R=2 USB arrivals p50_ms=1000.0 max_ms=1000.0", text)

    def test_bounded_parser_and_interval_window(self):
        stats = capture.Summary()
        stats.feed(b"$" + b"x" * 10000, 0)
        self.assertFalse(stats.line)
        stats.feed(b"$broken" + WIND, 0)
        for fields in (b"361,R,1,M,A", b"2,R,201,M,A", b"2,R,nan,K,A",
                       b"2,R,3,N,V", b"2,R,0,X,A", b"2,T,0,N,A"):
            stats.feed(sentence(b"WIMWV," + fields), 1)
        self.assertEqual(stats.valid, {"WI": 1})
        self.assertEqual(stats.malformed, 2)
        for t in range(3, 520):
            stats.feed(WIND, t)
        self.assertEqual(len(stats.gaps["WI"]), 512)
        self.assertEqual(stats.peak["WI"], 3000)

    def test_cli_exclusive_file_and_default_usb_rate(self):
        serial = Mock()
        port = FakePort([(0.1, WIND), (1, b"")])
        serial.Serial.return_value = nullcontext(port)
        with tempfile.TemporaryDirectory() as tmp, patch.dict(sys.modules, serial=serial):
            path = Path(tmp) / "sample.bin"
            args = ["--port", "FAKE", "--seconds", "1", "--output", str(path)]
            with patch.object(capture.time, "monotonic", lambda: port.now), redirect_stdout(io.StringIO()):
                capture.main(args)
            with self.assertRaises(SystemExit), redirect_stderr(io.StringIO()):
                capture.main(args)
            serial.Serial.assert_called_once_with("FAKE", 115200, timeout=0.05)
            self.assertEqual(path.read_bytes(), WIND)


if __name__ == "__main__":
    unittest.main()
