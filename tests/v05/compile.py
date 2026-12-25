"""Compile, never upload. Test this tree or a freshly extracted offline kit."""
import argparse
import os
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


def check_sources(kit):
    # Compare the full sketch and library, including the nested sketch sources.
    # Git checkouts and published ZIPs can use different line endings.
    def sources(folder):
        return {p.relative_to(folder): p.read_text(encoding="utf-8")
                for p in folder.rglob("*") if p.suffix in (".ino", ".cpp", ".c", ".h", ".hpp")}

    boat = kit / "libraries/BoatWind"
    for original, packed in [(ROOT / "examples/WindBridge05", kit / "WindBridge05"),
                             (ROOT / "src", boat / "src")]:
        if sources(original) != sources(packed):
            raise SystemExit(f"Offline sources differ from {original}: {packed}")
    if (ROOT / "library.properties").read_text(encoding="utf-8") != (
            boat / "library.properties").read_text(encoding="utf-8"):
        raise SystemExit("Offline BoatWind library metadata differs from the repository")


def check_includes(kit, output):
    # Check the actual compiler arguments, not the CLI's list of candidate libraries.
    def normalize(text):
        return os.path.normcase(text).replace("\\", "/")

    log = normalize(output.replace('"', '').replace("'", '').replace("\\ ", " "))
    for name in ("BoatWind", "UTFT", "Wire", "SPI", "NMEA2000", "NMEA2000_mcp", "CAN_BUS_Shield"):
        folder = kit / "libraries" / name
        headers = folder / "src" if (folder / "src").is_dir() else folder
        if not headers.is_dir() or normalize(f"-I{headers}") not in log:
            raise SystemExit(f"Combined build did not include the packaged library: {folder}\n" +
                             "\n".join(s for s in output.splitlines() if "Using library" in s))
    print("Verified all seven library include paths in the extracted kit.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cli", default="arduino-cli")
    parser.add_argument("--can-libs", type=Path)
    parser.add_argument("--utft", type=Path, help="Path to UTFT 2.83 if outside sketchbook")
    parser.add_argument("--kit", type=Path, help="Arduino folder in the freshly extracted offline ZIP")
    args = parser.parse_args()
    kit = args.kit.resolve() if args.kit else None
    if kit:
        if args.can_libs or args.utft:
            parser.error("--kit uses only the libraries in the archive")
        check_sources(kit)
    cases, reject = dict(CASES), dict(REJECT)
    if args.can_libs or kit:
        cases["can16"] = CASES["direct"].replace("HANDOFF=1", "HANDOFF=2") + " BW_PANEL=1 " + CAN
        cases["can8"] = "BW_SOURCE=Listener BW_CAN_MHZ=8 " + CAN
        reject["BW_SOURCE=Digital BW_CAN=1 BW_SPI_CLEAR=1"] = "identity fields"

    def compile_sketch(build, options):
        argv = [args.cli, "compile", "-b", "arduino:avr:mega",
                "--build-path", str(build), "--warnings", "all"]
        if kit:
            argv.extend(["--libraries", str(kit / "libraries")])
            if build.name == "can16":
                argv.append("--verbose")
        else:
            argv.extend(["--library", "."])
        if "BW_PANEL=1" in options and args.utft:
            argv.extend(["--library", str(args.utft.resolve())])
        if "BW_CAN=1" in options and args.can_libs:
            argv.extend(["--libraries", str(args.can_libs.resolve())])
        if options:
            flags = " ".join("-D" + item for item in options.split())
            argv.extend(["--build-property", "compiler.cpp.extra_flags=" + flags])
        sketch = kit / "WindBridge05" if kit else ROOT / "examples/WindBridge05"
        return subprocess.run([*argv, str(sketch)], cwd=ROOT, env=env,
                              stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                              text=True, errors="replace")

    with tempfile.TemporaryDirectory(prefix="wind05-") as d:
        env = os.environ.copy()
        if kit:
            sketchbook = Path(d) / "sketchbook"
            sketchbook.mkdir()
            env["ARDUINO_DIRECTORIES_USER"] = str(sketchbook)
        for label, options in cases.items():
            print("Building", label, flush=True)
            result = compile_sketch(Path(d) / label, options)
            if result.returncode:
                raise SystemExit(result.stdout)
            if kit and label == "can16":
                check_includes(kit, result.stdout)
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
