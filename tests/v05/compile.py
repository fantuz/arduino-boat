"""Compile, never upload. Optional --can-libs points to the pinned libraries."""
import argparse
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
EEPROM = "BW_EEPROM_BASE=4032"  # For compilation only. No assigned board address.
CAN = "BW_CAN=1 BW_SPI_CLEAR=1 BW_CAN_UNIQUE=123456 BW_CAN_MFG=2046 BW_CAN_PRODUCT=1"
CASES = {
    "default": "",
    "panelDemo": "BW_PANEL=1",
    "panel": "BW_SOURCE=Digital BW_PANEL=1 BW_DE_PIN=Pins05::manualDE BW_TX3=1",
    "digital": "BW_SOURCE=Digital BW_TX3=1",
    "analog": "BW_SOURCE=Analog BW_PANEL=1 BW_DE_PIN=Pins05::manualDE BW_USB=Diagnostics BW_TX3=1",
    "listener": "BW_SOURCE=Listener BW_PANEL=1 BW_TX3=1 BW_USB=Sentences BW_USB_VTG=1 BW_WP_LAT=0.0f BW_WP_LON=0.0f",
    "capture": "BW_SOURCE=Listener BW_USB=Capture",
    "service": f"BW_SOURCE=Digital {EEPROM} BW_SERVICE=1",
    "direct": f"BW_SOURCE=Digital BW_TX3=1 BW_DE_PIN=Pins05::manualDE BW_SERVICE_PIN=1 BW_USB=Diagnostics {EEPROM} BW_WATCHDOG=1 BW_RESET_HANDOFF=1",
    "handoff": f"BW_SOURCE=Analog BW_TX3=1 BW_USB=Diagnostics {EEPROM} BW_WATCHDOG=1 BW_RESET_HANDOFF=2",
}
REJECT = {
    "BW_TX2=1": "Remove BW_TX2",
    "BW_SOURCE=Digital BW_CAN=1": "Verify shield pins",
    "BW_USB_VTG=1": "VTG requires",
    "BW_WP_LAT=0": "Define both",
    "BW_TX3=1": "must never drive field outputs",
    "BW_SOURCE=Digital BW_USB=Capture": "Capture needs",
    "BW_EEPROM_BASE=4033": "Reserve two adjacent",
    "BW_WATCHDOG=1": "Set BW_RESET_HANDOFF",
}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cli", default="arduino-cli")
    parser.add_argument("--can-libs", type=Path)
    parser.add_argument("--utft", type=Path, help="Path to UTFT 2.83 if outside sketchbook")
    args = parser.parse_args()
    cases, reject = dict(CASES), dict(REJECT)
    if args.can_libs:
        cases["can16"] = CASES["direct"].replace("HANDOFF=1", "HANDOFF=2") + " BW_PANEL=1 " + CAN
        cases["can8"] = "BW_SOURCE=Listener BW_CAN_MHZ=8 " + CAN
        reject["BW_SOURCE=Digital BW_CAN=1 BW_SPI_CLEAR=1"] = "identity fields"

    def compile_sketch(build, options):
        argv = [args.cli, "compile", "--library", ".", "-b", "arduino:avr:mega",
                "--build-path", str(build), "--warnings", "all"]
        if "BW_PANEL=1" in options and args.utft:
            argv.extend(["--library", str(args.utft.resolve())])
        if "BW_CAN=1" in options and args.can_libs:
            argv.extend(["--libraries", str(args.can_libs.resolve())])
        if options:
            flags = " ".join("-D" + item for item in options.split())
            argv.extend(["--build-property", "compiler.cpp.extra_flags=" + flags])
        return subprocess.run([*argv, "examples/WindBridge05"], cwd=ROOT,
                              stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                              text=True, errors="replace")

    with tempfile.TemporaryDirectory(prefix="wind05-") as d:
        for label, options in cases.items():
            print("Building", label, flush=True)
            result = compile_sketch(Path(d) / label, options)
            if result.returncode:
                raise SystemExit(result.stdout)
            for line in result.stdout.splitlines():
                if "warning:" in line or line.startswith(("Sketch uses", "Global variables")):
                    print(line)
        for i, (options, expected) in enumerate(reject.items()):
            result = compile_sketch(Path(d) / ("rejected" + str(i)), options)
            if not result.returncode or expected not in result.stdout:
                raise SystemExit("Expected configuration rejection for " + options + "\n" + result.stdout)
            print("Correctly rejected", options)


if __name__ == "__main__":
    main()
