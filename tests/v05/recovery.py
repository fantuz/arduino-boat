"""Exercise the actual Mega protocol and file format without any USB access."""
from hashlib import sha256
from pathlib import Path
import os
import subprocess
import sys
import tarfile
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools/lcd05"))
from arduino_kit import AVR  # noqa: E402


def stock_boot():
    """Read the stock image in the verified core. Never distribute or flash this fixture."""
    source = ROOT / "build/arduino-kit" / AVR[0]
    if sha256(source.read_bytes()).hexdigest() != AVR[2]:
        raise ValueError("Unexpected AVR archive")
    with tarfile.open(source, "r:bz2") as src:
        path = "ArduinoCore-avr-1.8.8/bootloaders/stk500v2/stk500boot_v2_mega2560.hex"
        records = src.extractfile(path).read().decode("ascii").splitlines()
    base = 0
    boot = bytearray([0xff]) * 8192
    for line in records:
        data = bytes.fromhex(line[1:])
        assert not sum(data) % 256 and len(data) == data[0] + 5
        if data[3] == 2:
            base = int.from_bytes(data[4:-1], "big") << 4
        elif data[3] == 0:
            pos = base + int.from_bytes(data[1:3], "big") - 0x3e000
            assert 0 <= pos <= len(boot) - data[0]
            boot[pos:pos + data[0]] = data[4:-1]
    return boot


def main():
    with TemporaryDirectory(prefix="Mega test ") as folder:
        temp = Path(folder)
        boot = temp / "boot.bin"
        boot.write_bytes(stock_boot())
        sources = ROOT / "tools/lcd05/recovery"
        tests = ROOT / "tests/v05"
        binary = temp / "RecoveryTests.exe"
        compiler = (Path(os.environ["SystemRoot"]) / "Microsoft.NET/Framework/v4.0.30319/csc.exe"
                    if os.name == "nt" else "mcs")
        subprocess.run([compiler, "-nologo", "-warnaserror+", "-checked+",
                        "-main:RecoveryTests", "-out:" + str(binary),
                        sources / "Mega.cs", sources / "Recovery.cs",
                        tests / "SimulatedMega.cs", tests / "RecoveryTests.cs"], check=True)
        runtime = [] if os.name == "nt" else ["mono"]
        subprocess.run([*runtime, binary, boot], check=True, cwd=temp)


if __name__ == "__main__":
    main()
