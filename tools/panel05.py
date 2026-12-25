"""Synthetic WindBridge05 panel input. No device is opened unless --port is supplied."""
import argparse
import sys
from contextlib import ExitStack
from simulate import sentence, send


def records(seconds=30):
    """Two slots per second, each well below 240 bytes at 4800 baud 8N1."""
    for tick in range(seconds * 2):
        t = tick // 2
        phase = t % 30
        utc = f"12{t // 60:02d}{t % 60:02d}"
        out = bytearray()
        if not tick % 2:
            if not 20 <= phase < 25:
                status = "V" if phase == 19 else "A"
                out += sentence(f"GNRMC,{utc},{status},0000.000,N,00000.000,E,10.0,090.0,010101,,,A")
            if not 6 <= phase < 12:
                out += sentence("SDDPT,3.7,-0.5,50.0")
        else:
            out += sentence(f"GPGGA,{utc},0000.000,N,00000.000,E,1,08,1.0,17.2,M,0.0,M,,")
        if not 13 <= phase < 17:
            out += sentence(f"WIMWV,{(350+tick*2)%360}.0,R,7.2,N,A")
        if not out:
            # Maintain the slot clock even if all selected fields are silent.
            out += sentence("IIVPW,4.0,N,2.1,M")
        yield 0, bytes(out)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--seconds", type=int, default=30)
    parser.add_argument("--port", help="Separate bench USB-UART transmitter only, 4800 8N1")
    args = parser.parse_args()
    if not 1 <= args.seconds <= 3600:
        parser.error("choose 1 to 3600 seconds")
    with ExitStack() as stack:
        stream = sys.stdout.buffer
        if args.port:
            try:
                import serial
            except ImportError:
                parser.error("install pyserial to use --port")
            stream = stack.enter_context(serial.Serial(args.port, 4800, write_timeout=2))
        send(records(args.seconds), stream, 2, bool(args.port))


if __name__ == "__main__":
    try:
        main()
    except OSError as exc:
        sys.exit(str(exc))
