"""Generate synthetic NMEA 0183 wind or replay a captured byte stream."""
import argparse
from contextlib import ExitStack
import math
from pathlib import Path
import sys
import time


def sentence(body, corrupt=False):
    checksum = 0
    for byte in body.encode("ascii"):
        checksum ^= byte
    if corrupt:
        checksum ^= 1
    return f"${body}*{checksum:02X}\r\n".encode("ascii")


def generate(count, talker, faults):
    """Yield (extra pause in seconds, bytes). Fault slots repeat every 12 lines."""
    for index in range(count):
        slot = index % 12 if faults else -1
        angle = (350 + 5 * index) % 360
        speed = 8 + 2 * math.sin(index * math.pi / 6)
        if slot == 4:
            body = f"{talker}MWV,,R,,N,V"
        elif slot == 6:
            body = f"{talker}VPW,4.0,N,2.1,M"
        else:
            reference = "T" if slot == 5 else "R"
            body = f"{talker}MWV,{angle:.1f},{reference},{speed:.1f},N,A"
        yield (3 if slot == 7 else 0), sentence(body, corrupt=slot == 3)


def send(records, stream, hz, pace):
    due = time.monotonic()
    for gap, data in records:
        if pace:
            time.sleep(max(0, due + gap - time.monotonic()))
            due = time.monotonic() + 1 / hz
        if stream.write(data) != len(data):
            raise OSError("short stream write")
        stream.flush()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--count", type=int, help="number of generated lines (default 12)")
    parser.add_argument("--hz", type=int, choices=(1, 2, 4), default=2,
                        help="lines per second when paced (default 2)")
    parser.add_argument("--talker", choices=("WI", "II"), help="default WI")
    parser.add_argument("--faults", action="store_true", help="inject bad and missing data")
    parser.add_argument("--replay", type=Path, help="read a capture verbatim to EOF")
    parser.add_argument("--pace", action="store_true", help="pace standard output")
    parser.add_argument("--port", help="write to this bench serial port at 4800 8N1 (requires pyserial)")
    args = parser.parse_args()
    if args.count is not None and args.count < 1:
        parser.error("--count must be positive")
    if args.replay is not None and (args.faults or args.count is not None or args.talker):
        parser.error("--replay cannot be combined with --faults, --count or --talker")

    with ExitStack() as stack:
        if args.replay is not None:
            capture = stack.enter_context(args.replay.open("rb"))
            records = ((0, data) for data in capture)
        else:
            records = generate(args.count or 12, args.talker or "WI", args.faults)
        if args.port:
            try:
                import serial
            except ImportError:
                parser.error("install pyserial to use --port")
            stream = stack.enter_context(serial.Serial(args.port, baudrate=4800, bytesize=8,
                                                       parity="N", stopbits=1, write_timeout=2))
        else:
            stream = sys.stdout.buffer  # Already framed as CRLF, even on Windows.
        send(records, stream, args.hz, args.pace or bool(args.port))


if __name__ == "__main__":
    try:
        main()
    except OSError as exc:
        sys.exit(str(exc))
