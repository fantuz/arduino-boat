"""Run the offline C++ and simulator tests with Python 3.8+ and a C++17 compiler."""

import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


ROOT = Path(__file__).resolve().parents[1]
MODULES = {
    "acquisition": "src/BoatAcquisition.cpp",
    "input": "src/BoatNmeaInput.cpp",
    "output": "src/BoatNmeaOutput.cpp",
}
MEGA = "__AVR_ATmega2560__"


def find_compiler():
    requested = os.environ.get("CXX")
    candidates = ["c++", "g++", "clang++"]
    if os.name == "nt":
        candidates.insert(0, "cl")
    for name in [requested] if requested else candidates:
        compiler = shutil.which(name)
        if compiler:
            return os.path.abspath(compiler)
    if requested and requested.lower() not in ("cl", "cl.exe"):
        sys.exit(f"Cannot find the requested CXX executable: {requested}")

    # Load just the MSVC search paths when running outside a developer prompt.
    vs = Path(os.environ.get("ProgramFiles(x86)", "")) / "Microsoft Visual Studio"
    where = vs / "Installer/vswhere.exe"
    if os.name == "nt" and where.is_file():
        install = subprocess.check_output([
            where, "-latest", "-products", "*", "-utf8", "-requires",
            "Microsoft.VisualStudio.Component.VC.Tools.x86.x64", "-property", "installationPath",
        ], encoding="utf-8").strip()
        setup = Path(install) / "VC/Auxiliary/Build/vcvars64.bat"
        if install and setup.is_file():
            paths = subprocess.check_output(
                f'cmd.exe /d /u /c call "{setup}" >nul && set PATH && set INCLUDE && set LIB',
                encoding="utf-16-le",
            )
            for line in paths.splitlines():
                key, _, value = line.partition("=")
                if key.upper() in ("PATH", "INCLUDE", "LIB", "LIBPATH"):
                    os.environ[key] = value
            return "cl"
    sys.exit("Install a C++17 compiler or set CXX to its executable.")


def run_suite(build):
    cxx = find_compiler()
    msvc = Path(cxx).stem.lower() in ("cl", "clang-cl")
    flags = (["/nologo", "/std:c++17", "/O2", "/EHsc", "/W4", "/WX", "/UNDEBUG"]
             if msvc else ["-std=c++17", "-O2", "-Wall", "-Wextra", "-Werror", "-UNDEBUG"])
    binary = build / ("test.exe" if os.name == "nt" else "test")

    def test(name, sources, includes=(), defines=(), data=None):
        print("Testing", name, *defines, flush=True)
        args = [cxx, *flags]
        args.extend(("/I" if msvc else "-I") + str(ROOT / path) for path in (*includes, "src"))
        args.extend(("/D" if msvc else "-D") + symbol for symbol in defines)
        args.extend(ROOT / path for path in (f"tests/{name}.cpp", *sources))
        args.extend(["/Fe:" + str(binary)] if msvc else ["-o", binary])
        subprocess.run(args, cwd=build, check=True)
        subprocess.run([binary], cwd=build, input=data, check=True)

    for board in (MEGA, "ARDUINO_AVR_UNO"):
        for sketch in ("DIGITAL", "ANALOG"):
            test("bench", ["src/BoatWind.cpp"], ["tests/mock"], [board, sketch])

    for name, source in MODULES.items():
        test(name, [source])

    for script in ("simulator", "capture"):
        print("Testing", script, flush=True)
        subprocess.run([sys.executable, "-B", f"tests/{script}.py"], cwd=ROOT, check=True)
    # Keep the NMEA CRLF bytes intact, including on Windows.
    wire = subprocess.check_output([sys.executable, "tools/simulate.py", "--faults"], cwd=ROOT)
    for options in ((), ("BOAT_SOURCE=Analog",),
                    ("BOAT_USB=Diagnostics",),
                    ("BOAT_SOURCE=Demo",), ("BOAT_SOURCE=Listener",),
                    ("BOAT_SOURCE=Listener", "BOAT_RELAY=1"),
                    ("BOAT_SOURCE=Listener", "BOAT_USB=Capture")):
        test("performance", MODULES.values(), ["tests/mega"], [MEGA, *options], wire)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="arduino-boat-") as temp:
        run_suite(Path(temp))
    print("All offline tests passed.")
