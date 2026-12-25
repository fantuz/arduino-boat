"""Collect editable sources for the offline Mega 2560 sketchbook."""
from hashlib import sha256
from io import BytesIO
from pathlib import Path
import re
import tarfile
from time import sleep
from urllib.request import urlopen
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent

# Public upstream archives, never files from the packager's installed sketchbook.
# Each GitHub archive contains a single <repository>-<commit>/ directory.
GITHUB = {
    "UTFT": ("hexdump", "8ea6174e2d67e216219c6952745047de8ebe0909",
             "3aeec8b1c465cae19ae92213422f4fd5e481f9942e4625de5a7a1c6fa3b5a50e",
             r"UTFT\.(cpp|h)|DefaultFonts\.c|memorysaver\.h|keywords\.txt|README\.md|"
             r"(hardware|tft_drivers)/[\w/-]+\.h|License/License - CC BY-NC-SA 3\.0 - (Legal|Summary)\.pdf"),
    "NMEA2000": ("ttlappalainen", "bbcd60fbc484e0d4b69406ea34c51acd2f754d8f",
                 "21b313343000350ef148801d41941e43db0e28f586d6d20508dc685b7ebf2c1a",
                 r"src/\w+\.(cpp|h|tpp)|library\.properties|README\.adoc"),
    "NMEA2000_mcp": ("ttlappalainen", "53cf6eae69cb71f9ac87f037ab1dfd3722e98776",
                     "318e7621d02ed052d2ec322f172051f9b91cd6f5b06705b2cb9ed2096f3d2f6e",
                     r"NMEA2000_mcp\.(cpp|h)|library\.properties|README\.adoc"),
    "CAN_BUS_Shield": ("ttlappalainen", "0cd860338efb30c3fe963268530bdc726b6783e4",
                       "3beb575c2d82cc09b4211c29cf106a523ca5396f1b18917d137ed875f8b767d3",
                       r"mcp_can\.(cpp|h)|mcp_can_dfs\.h|License\.txt|library\.json"),
}
AVR = ("avr-1.8.8.tar.bz2", "https://downloads.arduino.cc/cores/staging/avr-1.8.8.tar.bz2",
       "a234c2a43dcd01ce54be665806f183b8e6ec4e966d2e3e0c3358b63023d6390c")
LGPL = ("LGPL-2.1.txt", "https://raw.githubusercontent.com/spdx/license-list-data/v3.26.0/text/LGPL-2.1-only.txt",
        "5749785c8bdefafcb5d798270ed0a967036fe2ca63dcedade1627565dfef81d2")


def verified_input(cache, fetch, name, url, expected):
    """Verify each input before reading any members or caching a new download."""
    path = cache / name
    if path.is_file():
        data = path.read_bytes()
    elif fetch:
        for attempt in range(3):
            print(f"Downloading {name}", flush=True)
            try:
                with urlopen(url, timeout=90) as response:
                    data = response.read()
                break
            except OSError:
                if attempt == 2:
                    raise
                sleep(2 ** attempt)
    else:
        raise FileNotFoundError(f"Missing {name}. Run offline.py --fetch once while online.")
    if sha256(data).hexdigest() != expected:
        raise ValueError(f"Unexpected SHA-256 for {name}. Check the upstream source before repackaging.")
    if not path.exists():
        cache.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
    return data


def dependencies(cache, fetch):
    """Read only the pinned, verified inputs. No archive is extracted or executed."""
    files = {}
    records = []

    def verified(name, url, expected):
        data = verified_input(cache, fetch, name, url, expected)
        records.append(f"{name}\n{url}\nSHA-256 {expected}\n")
        return data

    for library, (owner, revision, digest, pattern) in GITHUB.items():
        prefix = f"{library}-{revision}"
        url = f"https://codeload.github.com/{owner}/{library}/zip/{revision}"
        with ZipFile(BytesIO(verified(prefix + ".zip", url, digest))) as src:
            for item in src.namelist():
                root, _, name = item.partition("/")
                if root == prefix and re.fullmatch(pattern, name):
                    files[f"libraries/{library}/{name}"] = src.read(item)

    # The sketchbook works independently of the optional Windows tools.
    with tarfile.open(fileobj=BytesIO(verified(*AVR)), mode="r:bz2") as src:
        for member in src:
            _, _, name = member.name.partition("/")
            if member.isfile() and re.fullmatch(
                    r"libraries/(Wire|SPI)/(library\.properties|src/[\w/]+\.(h|c|cpp))", name):
                files[name] = src.extractfile(member).read()
    files["LGPL-2.1.txt"] = verified(*LGPL)
    files["SOURCES.txt"] = "\n".join(records).encode("utf-8")
    return files


def add_sketchbook(archive, libraries):
    for name, data in libraries.items():
        archive.writestr("Arduino/" + name, data)
    archive.write(HERE / "arduino.html", "Arduino/START.html")
    archive.write(ROOT / "library.properties", "Arduino/libraries/BoatWind/library.properties")
    for folder, target in [(ROOT / "examples/WindBridge05", "WindBridge05"),
                           (ROOT / "src", "libraries/BoatWind/src")]:
        for path in sorted(folder.rglob("*")):
            if path.is_file() and path.suffix in {".ino", ".h", ".cpp", ".c", ".hpp", ".S"}:
                archive.write(path, f"Arduino/{target}/{path.relative_to(folder).as_posix()}")
