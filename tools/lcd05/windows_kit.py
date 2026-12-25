"""Add a self-contained Windows compilation environment for the Mega 2560."""
from io import BytesIO
from pathlib import PurePosixPath
import tarfile
from zipfile import ZipFile, ZIP_STORED

from arduino_kit import AVR, HERE, verified_input

PACKAGES = "Windows/data/packages/"
BUILTIN = PACKAGES + "builtin/tools/"
GCC_VERSION = "7.3.0-atmel3.6.1-arduino7"
GCC_ZIP = f"avr-gcc-{GCC_VERSION}-i686-w64-mingw32.zip"
GCC = (GCC_ZIP, f"https://downloads.arduino.cc/tools/{GCC_ZIP}",
       "a54f64755fff4cb792a1495e5defdd789902a2a3503982e81b898299cf39800e")
CTAGS = ("ctags-5.8-arduino12-windows_386.tar.gz",
         "https://downloads.arduino.cc/tools/ctags/ctags-5.8-arduino12-windows_386.tar.gz",
         "5759a00d981e2eeaa60f963a9f327a1f53e9c9e02f0dd8acd508d433c4e4f126")
CTAGS_REV = "740e75e1dca4adaaae8e66f16fc1573220235107"
CLI = ("arduino-cli_1.6.0_Windows_32bit.zip",
       "https://github.com/arduino/arduino-cli/releases/download/v1.6.0/arduino-cli_1.6.0_Windows_32bit.zip",
       "ce3681599b02a2c917a44a9a7caf2e4e87919ba38438b3c46ee1499f6771468a")
DISCOVERY = [
    ("serial-discovery", "1.5.2", "092a79abd00e0b7203e09c8a2c5132901f3f1365467dd91150b127ad69764c73"),
    ("mdns-discovery", "1.1.0", "59600b17e8ecfb6bb69118a50af2773bce0303557f76cf0f4c01a98ac22f079a"),
]
SOURCES = [
    ("arduino-cli", "50a0e80daf5d5a4e6cdf57b51fbfd71f07a43462",
     "2704fc91201bda5b9d0e57939f2c8f83e7eec5990cadfcfeb9566bbe3a935428"),
    ("serial-discovery", "fcbd39ac7c612a1dd8a9a300d0534324315e5908",
     "2c70046876870964f6f5c04024b6cbcf5361633e7a6c66bc5aa95afdb4231176"),
    ("mdns-discovery", "435f0445a9d70f48d7bbd4910da23394e8a44bf9",
     "1cab0364da8aea03d447988e7af98e5cb8ba257c58ba521c6b8570dc0a135fd6"),
    ("ctags", CTAGS_REV, "cc345b3199374d4e4b777dc67910708ec1c1223b56caee76f4c585044b5f46c5"),
    ("toolchain-avr", f"refs/tags/{GCC_VERSION}",
     "d11f6b805b1de75f4d80dc45cb94b1c697e484a63d90750d777a69b56d81c25f"),
]


def mega_file(name):
    """The ATmega2560 uses the avr6 multilib and shares headers with the 2561."""
    if name.endswith("libiconv-2.dll"):
        return False
    if name.startswith("avr/include/avr/io"):
        return name.split("/")[-1] in {"io.h", "iom2560.h", "iomxx0_1.h"}
    if name.startswith("avr/lib/"):
        return name.startswith(("avr/lib/avr6/", "avr/lib/ldscripts/"))
    if name.startswith("lib/gcc/avr/7.3.0/"):
        relative = name.removeprefix("lib/gcc/avr/7.3.0/")
        return (relative.startswith(("avr6/", "include/", "include-fixed/"))
                or relative in {"device-specs/specs-atmega2560", "device-specs/specs-avr6"})
    return True


def add_windows(archive, cache, fetch):
    records = ["""WindBridge v0.5 - portable Mega 2560 compiler for Windows
=========================================================
This kit uses unmodified files from the downloads listed below. SHA-256
values refer to the upstream archives. See Arduino/SOURCES.txt for the
sketch libraries. No download is needed to build the sketch.

Arduino CLI and the serial/mDNS discovery helpers include their own
LICENSE.txt (GNU GPL v3). Their sources, the Arduino ctags sources
(including COPYING) and the Arduino AVR compiler build scripts are in
Windows/Sources. For the Go programs, see go.mod and go.sum in each
source tree and use 'go mod download' to obtain the listed dependencies.
The AVR core and Mega variant are supplied as source. The full upstream
AVR platform URL and compiler source locations are included below.
This subset is for compilation only. No USB driver or uploader is included.
"""]

    def read(name, url, expected):
        records.append(f"{name}\n{url}\nSHA-256 {expected}\n")
        return verified_input(cache, fetch, name, url, expected)

    # Never copy settings from an installed IDE. Supply local indexes so the
    # first invocation can initialize the CLI without a package index download.
    launcher = (HERE / "Compile.cmd").read_text(encoding="ascii")
    archive.writestr("Compile.cmd", launcher.replace("\n", "\r\n"))
    archive.writestr("Windows/arduino-cli.yaml", "{}\n")
    archive.writestr("Windows/data/package_index.json", '{"packages":[]}\n')
    archive.writestr("Windows/data/library_index.json", '{"libraries":[]}\n')
    with ZipFile(BytesIO(read(*CLI))) as src:
        for name in ("arduino-cli.exe", "LICENSE.txt"):
            archive.writestr("Windows/" + name, src.read(name))

    for tool, version, digest in DISCOVERY:
        name = f"{tool}_v{version}_Windows_32bit.zip"
        url = f"https://downloads.arduino.cc/discovery/{tool}/{name}"
        with ZipFile(BytesIO(read(name, url, digest))) as src:
            for filename in (tool + ".exe", "LICENSE.txt"):
                archive.writestr(f"{BUILTIN}{tool}/{version}/{filename}",
                                 src.read(f"{tool}_windows_386/{filename}"))

    ctags = BUILTIN + "ctags/5.8-arduino12/"
    with tarfile.open(fileobj=BytesIO(read(*CTAGS)), mode="r:gz") as src:
        archive.writestr(ctags + "ctags.exe", src.extractfile("windows_386/ctags.exe").read())

    with tarfile.open(fileobj=BytesIO(read(*AVR)), mode="r:bz2") as src:
        for item in src:
            name = item.name.removeprefix("ArduinoCore-avr-1.8.8/")
            if item.isfile() and (name in {"boards.txt", "platform.txt"}
                                  or name.startswith(("cores/arduino/", "variants/mega/"))):
                archive.writestr(PACKAGES + "arduino/hardware/avr/1.8.8/" + name,
                                 src.extractfile(item).read())

    with ZipFile(BytesIO(read(*GCC))) as src:
        for item in src.infolist():
            name = item.filename.removeprefix("avr/")
            if not item.is_dir() and mega_file(name):
                archive.writestr(PACKAGES + f"arduino/tools/avr-gcc/{GCC_VERSION}/" + name,
                                 src.read(item))

    for tool, rev, digest in SOURCES:
        name = tool + ".zip"
        data = read(name, f"https://codeload.github.com/arduino/{tool}/zip/{rev}", digest)
        archive.writestr("Windows/Sources/" + name, data, compress_type=ZIP_STORED)
        if tool == "ctags":
            with ZipFile(BytesIO(data)) as src:
                archive.writestr(ctags + "COPYING", src.read(f"ctags-{rev}/COPYING"))

    notices = HERE / "windows-notices"
    for path in sorted(notices.glob("*.txt")):
        archive.writestr("Windows/Notices/" + path.name, path.read_text(encoding="utf-8"))
    records.append((notices / "AVR-SOURCES.txt").read_text(encoding="utf-8"))
    archive.writestr("Windows/SOURCES.txt", "\n".join(records))

    # Reject paths that would escape the extraction root or collide on Windows.
    seen = set()
    for name in archive.namelist():
        path = PurePosixPath(name)
        if (path.is_absolute() or ".." in path.parts or "\\" in name or ":" in name
                or name.casefold() in seen):
            raise ValueError(f"Invalid offline ZIP path: {name}")
        seen.add(name.casefold())
