"""Add the portable Windows tools and Mega 2560 driver files."""
from hashlib import sha256
from io import BytesIO
import os
from pathlib import Path, PurePosixPath
import subprocess
import tarfile
from tempfile import TemporaryDirectory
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
AVRDUDE = ("avrdude_8.0-arduino.1_Windows_32bit.tar.gz",
           "https://downloads.arduino.cc/tools/avrdude_8.0-arduino.1_Windows_32bit.tar.gz",
           "833aa1a66a8e70cd597fcfdbd7e559a91a00eca1d7aa3be2ce9bcadf7ccb987c")
USB_DRIVERS = {"arduino.inf", "arduino.cat", "genuino.inf", "genuino.cat"}
WCH = ("CH341SER.EXE", "https://www.wch-ic.com/download/file?id=65",
       "458c37bdafbe4ce3cd0baf728c232b4b765b36d7463956e9b94cdf099212cad1")
DISCOVERY = [
    ("serial-discovery", "1.5.2", "092a79abd00e0b7203e09c8a2c5132901f3f1365467dd91150b127ad69764c73"),
    ("mdns-discovery", "1.1.0", "59600b17e8ecfb6bb69118a50af2773bce0303557f76cf0f4c01a98ac22f079a"),
]
SOURCES = [
    ("avrdudes/avrdude", "d8c8cf1379c474aee1cc8685b9ec7da71feb8e2a",
     "24b9e1e77bae37ce336475d25acfc9bbf3ea007230d95b9abf945bef8acf3509"),
    ("arduino/avrdude-packing", "ead5b42b2563ec9173f94d5955843b6bb4091a0f",
     "686769b43f0e3c75505823522e71b0b9b7b224ad9454efb976952614009edc29"),
    ("arduino/crossbuild", "08cd49e6cbfc03e6b9108ff96c81d5a3a9b91145",
     "0f5257c67a3a2574a72c9fc7882f8cb4c88a4d242b7ba81e74c08fd0b6a475f6"),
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


def add_recovery(archive):
    """Compile the same two sources included in the kit, without test fixtures."""
    prefix = "Windows/Recovery/"
    sources = ("Mega.cs", "Recovery.cs")
    program = "MegaRecovery.exe"
    if os.name == "nt":
        compiler = [Path(os.environ["SystemRoot"]) / "Microsoft.NET/Framework/v4.0.30319/csc.exe",
                    "-codepage:65001"]
    else:
        compiler = ["mcs"]
    with TemporaryDirectory(prefix="windbridge-recovery-") as folder:
        for name in sources:
            data = (HERE / "recovery" / name).read_text(encoding="utf-8").encode("utf-8")
            (Path(folder) / name).write_bytes(data)
            archive.writestr(prefix + name, data)
        subprocess.run([*compiler, "-nologo", "-warnaserror+", "-checked+",
                        "-target:exe", "-platform:anycpu",
                        "-optimize+", "-out:" + program, *sources], cwd=folder, check=True)
        binary = (Path(folder) / program).read_bytes()
    archive.writestr(prefix + program, binary)
    print(f"{program} SHA-256 {sha256(binary).hexdigest()}", flush=True)


def add_windows(archive, cache, fetch):
    records = ["""WindBridge v0.5 - portable Mega 2560 tools for Windows
======================================================
Windows/Recovery/MegaRecovery.exe is built from the included Mega.cs
and Recovery.cs using the .NET Framework C# compiler or Mono mcs.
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
Drivers/Arduino contains unmodified Arduino and Genuino INF files and
signed catalogs from Arduino AVR Boards 1.8.8. The INF files are GPL v2
or later. See Drivers/Arduino/COPYING. Windows supplies usbser.sys.
No launcher installs drivers. See Arduino/START.html for USB setup.

Drivers/WCH/CH341SER.EXE is the original signed WCH CH340/CH341 installer,
version 4.0, copyright WCH (Nanjing Qinheng Microelectronics Co., Ltd.).
It is provided for matching USB serial interfaces under the vendor's terms.
https://www.wch-ic.com/downloads/ch341ser_exe.html
The signed file is pinned in tools/lcd05/vendor/WCH as the vendor URL
can change and is not always reachable from the GitHub build runner.
"""]

    def read(name, url, expected, *, bundled=None):
        records.append(f"{name}\n{url}\nSHA-256 {expected}\n")
        if bundled is not None:
            return verified_input(bundled, False, name, url, expected)
        return verified_input(cache, fetch, name, url, expected)

    add_recovery(archive)
    for name in ("Compile.cmd", "Upload.cmd", "Backup.cmd", "Restore.cmd"):
        launcher = (HERE / name).read_text(encoding="ascii")
        archive.writestr(name, launcher.replace("\n", "\r\n"))
    # Never copy settings from an installed IDE. Supply local indexes so the
    # first invocation can initialize the CLI without a package index download.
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

    uploader = PACKAGES + "arduino/tools/avrdude/8.0.0-arduino1/"
    archive.writestr("Drivers/WCH/CH341SER.EXE", read(*WCH, bundled=HERE / "vendor/WCH"))
    with tarfile.open(fileobj=BytesIO(read(*AVRDUDE)), mode="r:gz") as src:
        for name in ("bin/avrdude.exe", "etc/avrdude.conf", "LICENSE.txt"):
            data = src.extractfile("avrdude_Windows_32bit/" + name).read()
            archive.writestr(uploader + name, data)
            if name == "LICENSE.txt":
                archive.writestr("Drivers/Arduino/COPYING", data)  # GPL v2

    with tarfile.open(fileobj=BytesIO(read(*AVR)), mode="r:bz2") as src:
        for name in sorted(USB_DRIVERS):
            # Preserve the exact INF bytes covered by the matching catalog.
            member = src.extractfile("ArduinoCore-avr-1.8.8/drivers/" + name)
            archive.writestr("Drivers/Arduino/" + name, member.read())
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

    for project, rev, digest in SOURCES:
        tool = project.split("/")[-1]
        repo = project if "/" in project else "arduino/" + project
        name = tool + ".zip"
        data = read(name, f"https://codeload.github.com/{repo}/zip/{rev}", digest)
        archive.writestr("Windows/Sources/" + name, data, compress_type=ZIP_STORED)
        if tool == "ctags":
            with ZipFile(BytesIO(data)) as src:
                archive.writestr(ctags + "COPYING", src.read(f"ctags-{rev}/COPYING"))

    notices = HERE / "windows-notices"
    for path in sorted(notices.glob("*.txt")):
        archive.writestr("Windows/Notices/" + path.name, path.read_text(encoding="utf-8"))
    records.append((notices / "AVR-SOURCES.txt").read_text(encoding="utf-8"))
    records.append((HERE / "avrdude-notices/AVRDUDE-SOURCES.txt").read_text(encoding="utf-8"))
    archive.writestr("Windows/SOURCES.txt", "\n".join(records))

    # Reject paths that would escape the extraction root or collide on Windows.
    seen = set()
    for name in archive.namelist():
        path = PurePosixPath(name)
        if (path.is_absolute() or ".." in path.parts or "\\" in name or ":" in name
                or name.casefold() in seen):
            raise ValueError(f"Invalid offline ZIP path: {name}")
        seen.add(name.casefold())
