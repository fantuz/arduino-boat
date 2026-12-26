"""Compile and run v0.5 C++ tests with a virtual Mega. No devices or downloads."""
from pathlib import Path
import os
import runpy
import subprocess
import tempfile
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
SKETCH = ROOT / "examples" / "WindBridge05"
COMPILER = runpy.run_path(str(HERE.parent / "run.py"))["find_compiler"]

# Name, compiler defines for the actual sketch.
PROFILES = [
    ("demo", []),
    ("panel", ["BW_PANEL=1"]),
    ("digital", ["BW_SOURCE=Digital", "BW_TX3=1", "BW_DE_PIN=Pins05::manualDE", "BW_WATCHDOG=1", "BW_PANEL=1"]),
    ("analog", ["BW_SOURCE=Analog", "BW_TX3=1", "BW_PANEL=1"]),
    ("monitor", ["BW_SOURCE=Digital", "BW_PANEL=1"]),
    ("listener", ["BW_SOURCE=Listener", "BW_PANEL=1"]),
    ("relay", ["BW_SOURCE=Listener", "BW_TX3=1", "BW_USB=Sentences", "BW_USB_VTG=1",
               "BW_WP_LAT=0", "BW_WP_LON=1", "BW_PANEL=1"]),
    ("capture", ["BW_SOURCE=Listener", "BW_USB=Capture", "BW_PANEL=1"]),
    ("settings", ["BW_SOURCE=Listener", "BW_PANEL=1", "BW_EEPROM_BASE=4032", "BW_SERVICE_PIN=1"]),
]


def run(build):
    sys.path.insert(0, str(ROOT / "tools"))
    from panel05 import records
    # Preserve half-second slot boundaries for the virtual Mega.
    with (build / "panel.bin").open("wb") as stream:
        for _, data in records():
            assert 0 < len(data) < 240
            stream.write(bytes([len(data)]) + data)
    # Arduino copies only one example. Check the embedded v0.4 support files
    # against their originals so a future fix cannot drift silently.
    for name in ("AvrStorage.h", "Service.h", "Guard.h", "Gateway.h",
                 *(p.relative_to(SKETCH.parent / "WindBridge04") for p in
                   (SKETCH.parent / "WindBridge04/src").glob("*.*"))):
        if ((SKETCH / name).read_text(encoding="utf-8") !=
                (SKETCH.parent / "WindBridge04" / name).read_text(encoding="utf-8")):
            raise SystemExit(f"v0.4 support file mismatch: {name}")
    cxx = COMPILER()
    msvc = Path(cxx).stem.lower() in ("cl", "clang-cl")
    flags = (["/nologo", "/std:c++17", "/O2", "/EHsc", "/W4", "/WX", "/UNDEBUG"]
             if msvc else ["-std=c++17", "-O2", "-Wall", "-Wextra", "-Werror", "-UNDEBUG"])
    if os.environ.get("BOAT_SANITIZE"):
        if msvc:
            raise SystemExit("BOAT_SANITIZE requires Clang or GCC")
        flags = ["-std=c++17", "-O1", "-g", "-Wall", "-Wextra", "-Werror", "-UNDEBUG",
                 "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
                 "-fno-omit-frame-pointer"]
    base = [cxx, *flags, *(("/I" if msvc else "-I") + str(p / "src")
                           for p in (ROOT, SKETCH))]

    def call(args):
        subprocess.run(args, cwd=build, check=True)

    def test(name, sources, defs=None, label=""):
        print("Testing", name, label, flush=True)
        args = base.copy()
        if defs is not None:
            args.append(("/I" if msvc else "-I") + str(HERE / "mock"))
            args.extend(("/D" if msvc else "-D") + d for d in ["__AVR_ATmega2560__", *defs])
        exe = build / ("bench.exe" if os.name == "nt" else "bench")
        args += [HERE / (name + ".cpp"), *sources]
        args.extend(["/Fe:" + str(exe)] if msvc else ["-o", exe])
        call(args)
        call([exe])

    sources = [ROOT / "src" / (s + ".cpp") for s in
               ("BoatNmeaInput", "BoatNmeaOutput", "BoatAcquisition")]
    sources += [SKETCH / "src" / (s + ".cpp") for s in ("Wind", "Watchdog", "Settings", "Nav")]
    call([*base, "/c" if msvc else "-c", *sources])
    objects = {s.stem: build / (s.stem + (".obj" if msvc else ".o")) for s in sources}
    test("controls", [])
    test("nav_test", [objects["Nav"]])
    for label, defines in PROFILES:
        test("bridge", objects.values(), defines, label)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="boat-v05-") as folder:
        run(Path(folder))
    print("All v0.5 offline tests passed.")
