"""Compile and run v0.4 C++ tests with a virtual Mega. No devices or downloads."""
from pathlib import Path
import os
import runpy
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
SKETCH = ROOT / "examples" / "WindBridge04"
COMPILER = runpy.run_path(str(HERE.parent / "run.py"))["find_compiler"]

# Name, compiler defines for the actual sketch.
PROFILES = [
    ("demo", []),
    ("digital", ["BW_SOURCE=Digital", "BW_TX2=1", "BW_DE_PIN=7", "BW_WATCHDOG=1"]),
    ("analog", ["BW_SOURCE=Analog", "BW_TX2=1", "BW_USB=Diagnostics"]),
    ("listener", ["BW_SOURCE=Listener"]),
    ("relay", ["BW_SOURCE=Listener", "BW_TX2=1"]),
    ("capture", ["BW_SOURCE=Listener", "BW_USB=Capture"]),
    ("settings", ["BW_SOURCE=Listener", "BW_TX2=1", "BW_EEPROM_BASE=4032"]),
]


def run(build):
    cxx = COMPILER()
    msvc = Path(cxx).stem.lower() in ("cl", "clang-cl")
    flags = (["/nologo", "/std:c++17", "/O2", "/EHsc", "/W4", "/WX", "/UNDEBUG"]
             if msvc else ["-std=c++17", "-O2", "-Wall", "-Wextra", "-Werror", "-UNDEBUG"])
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
    sources += [SKETCH / "src" / (s + ".cpp") for s in ("Wind", "Watchdog", "Settings")]
    call([*base, "/c" if msvc else "-c", *sources])
    objects = {s.stem: build / (s.stem + (".obj" if msvc else ".o")) for s in sources}
    test("wind_filter", [objects["Wind"]])
    test("watchdog_test", [objects["Watchdog"]])
    test("settings_test", [objects["Settings"]])
    test("gateway", [])
    for label, defines in PROFILES:
        test("bridge", objects.values(), defines, label)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="boat-v04-") as folder:
        run(Path(folder))
    print("All v0.4 offline tests passed.")
