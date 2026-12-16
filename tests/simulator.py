"""Offline simulator checks. No serial device or third-party package required."""
import io
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import simulate


def run(*args):
    return subprocess.run([sys.executable, str(ROOT / "tools/simulate.py"), *args],
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=True).stdout


def valid(line):
    body, checksum = line[1:].split(b"*")
    value = 0
    for b in body:
        value ^= b
    return line[0] == ord("$") and checksum == ("%02X" % value).encode("ascii")


class SimulatorTest(unittest.TestCase):
    def test_default_and_ii(self):
        data = run()
        lines = data.split(b"\r\n")
        self.assertEqual(len(lines), 13)
        self.assertEqual(lines.pop(), b"")
        self.assertTrue(all(valid(line) for line in lines))
        self.assertEqual(lines[0], b"$WIMWV,350.0,R,8.0,N,A*2D")
        self.assertIn(b",0.0,R,", lines[2])
        self.assertEqual(run("--count", "1", "--talker", "II"),
                         b"$IIMWV,350.0,R,8.0,N,A*33\r\n")

    def test_faults_and_recovery(self):
        lines = run("--faults").splitlines()
        self.assertEqual([i for i, line in enumerate(lines) if not valid(line)], [3])
        self.assertEqual(lines[4], b"$WIMWV,,R,,N,V*34")
        self.assertIn(b",T,", lines[5])
        self.assertEqual(lines[6], b"$WIVPW,4.0,N,2.1,M*4B")
        self.assertIn(b",R,", lines[7])

    def test_pacing(self):
        for hz in (1, 2, 4):
            clock = [0.0]
            delays = []

            def advance(dt):
                clock[0] += dt
                delays.append(dt)

            with patch.object(simulate.time, "sleep", advance), \
                    patch.object(simulate.time, "monotonic", lambda: clock[0]):
                simulate.send(simulate.generate(9, "WI", True), io.BytesIO(), hz, True)
            self.assertEqual(delays, [0] + [1 / hz] * 6 + [3 + 1 / hz, 1 / hz])

    def test_byte_exact_replay(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "capture.bin"
            data = b"$II,1*00\r\n\n\xff\x00\r\n$partial"
            path.write_bytes(data)
            self.assertEqual(run("--replay", str(path)), data)
            with self.assertRaises(subprocess.CalledProcessError):
                run("--replay", str(path), "--faults")


if __name__ == "__main__":
    unittest.main()
