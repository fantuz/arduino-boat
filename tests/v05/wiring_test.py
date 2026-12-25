"""Verify generated wiring and exercise a second layout without touching the sketch."""
import argparse
from pathlib import Path
import re
import sys
from tempfile import TemporaryDirectory

from PIL import Image
from pypdf import PdfReader

DOCS = Path(__file__).resolve().parents[2] / "docs"
sys.path.insert(0, str(DOCS))
from pins05 import HEADER, SKETCH, Pins
from render_bridge05 import PAGES, render_guide, render_pdf


def check_drivers():
    """Reject literal wiring overrides and unreviewed changes to fixed buses."""
    def compact(name):
        source = (SKETCH / name).read_text(encoding="utf-8")
        return re.sub(r"\s+", "", re.sub(r"/\*.*?\*/|//[^\n]*", "", source, flags=re.S))

    main = compact("WindBridge05.ino")
    sensors = compact("MegaSensors.h")
    profile = compact("Profile.h")
    assert not re.search(r"(?:digitalRead|pinMode|digitalPinToInterrupt)\(\d", main)
    assert set(re.findall(r"Serial[1-3]\.", sensors)) == {"Serial2."}
    assert "Serial3.read()" in main and "sendWhole(Serial3,line)" in main
    assert "Serial1." not in main and "Serial2." not in main
    for signal in ("encoderA", "encoderB", "pageButton"):
        assert f"pinMode(Pins05::{signal}," in main
        assert f"digitalRead(Pins05::{signal})" in main
    assert "servicePin=Pins05::service;" in profile and "digitalRead(Profile::servicePin)" in main
    assert "pin==-1||pin==Pins05::manualDE" in profile
    assert "static_assert(validDirectionPin(BW_DE_PIN)," in profile
    assert "Pins05::cups-54" in sensors and "Profile::adapter.directionPin" in sensors
    assert "cs=Pins05::canCS;" in compact("MegaCan.h")
    assert ("CTE32HR,Pins05::lcdRS,Pins05::lcdWR,Pins05::lcdCS,Pins05::lcdReset"
            in compact("Panel.h"))


def verify_guide_and_pdf(guide, pdf, p):
    assert f"Pin map `{p.code}`" in guide and "${" not in guide
    for label in vars(p).values():
        assert re.search(rf"\b{label}\b", guide), label
    assert f"{p.service} / {p.serviceAlias}" in guide
    assert f"BW_DE_PIN={p.manualNumber}" in guide
    assert f"{p.lcdRS}, {p.lcdWR}, {p.lcdCS}, {p.lcdReset}" in guide

    reader = PdfReader(str(pdf))
    assert len(reader.pages) == len(reader.outline) == len(PAGES) == 12
    pages = {}
    for i, (name, page) in enumerate(zip(PAGES, reader.pages), 1):
        text = " ".join(page.extract_text().split())
        assert f"PIN MAP {p.code}" in text and f"{i:02} / 12" in text, name
        assert f"wiring05/{name}.png" in guide, name
        pages[name] = text

    def contains(name, *strings):
        for s in strings:
            assert s in pages[name], f"{name}: missing {s!r}"

    contains("ports", f"{p.encoderA} / {p.encoderB}", f"{p.pageButton} Page button",
             f"{p.cups} Analog only", f"Manual {p.manualDE} adapter", f"Keep {p.service} open")
    contains("lcd", "D22 DB8", "D37 DB0", f"{p.lcdRS} RS / D-C {p.lcdWR} WR "
             f"{p.lcdCS} CS {p.lcdReset} LCD RST")
    for pin, phase in [(p.encoderA, "A"), (p.encoderB, "B")]:
        suffix = {"D19": " / RX1", "D18": " / TX1"}.get(pin, "")
        contains("controls", f"{pin}{suffix} {phase} Quadrature {phase}")
    contains("controls", f"{p.pageButton} Switch contact")
    contains("motion", "D20 / SDA", "D21 / SCL")
    for name in ("digital", "analog", "manual", "manual-analog"):
        contains(name, "D16 / TX2", "D17 / RX2")
        if name.startswith("manual"):
            contains(name, f"{p.manualDE} DE", f"R1 holds {p.manualDE} low",
                     f"BW_DE_PIN={p.manualNumber} ")
        else:
            contains(name, f"{p.manualDE} unused", "BW_DE_PIN=-1 ")
        if "analog" in name:
            contains(name, f"Test {p.cups} before connecting")
            assert re.search(rf"\b{p.cups}\b", pages[name].split("Two yellow leads")[0])
    contains("nmea", "D15 / RX3", "D14 / TX3")
    contains("can", "D50 / MISO", "D51 / MOSI", "D52 / SCK", f"{p.canCS} / CS CS")
    contains("bench", f"Strap pin 1 {p.service} / {p.serviceAlias}", "D15 / RX3")
    contains("checklist", f"{p.encoderA} = A, {p.encoderB} = B", f"closes {p.pageButton} to GND",
             f"{p.manualDE} open", f"{p.cups} divider", f"CS on {p.canCS}",
             f"{p.service} / {p.serviceAlias}", f"RS {p.lcdRS}, WR {p.lcdWR}, CS {p.lcdCS}, RST {p.lcdReset}")


def alternate_layout():
    with TemporaryDirectory() as folder:
        source = HEADER.read_text(encoding="utf-8")
        header = Path(folder) / HEADER.name

        def layout(**changes):
            body = source
            for role, pin in changes.items():
                body, count = re.subn(rf"(constexpr\s+uint8_t\s+{role}\s*=\s*)\d+;",
                                      rf"\g<1>{pin};", body)
                assert count == 1
            header.write_text(body, encoding="utf-8")
            return Pins.read(header)

        pins = layout(encoderA=3, encoderB=2, pageButton=18, manualDE=12,
                      cups=69, service=64, lcdRS=42, lcdWR=43, lcdCS=44, lcdReset=45, canCS=49)
        assert pins.cups == "A15" and pins.service == "A10" and pins.serviceAlias == "D64"
        pdf = Path(folder) / "remap.pdf"
        render_pdf(pdf, pins)
        verify_guide_and_pdf(render_guide(pins), pdf, pins)
        for bad in [dict(pageButton=7, manualDE=7), dict(lcdCS=22), dict(cups=16),
                    dict(encoderA=9), dict(canCS=52), dict(service=54, cups=54),
                    dict(manualDE=15), dict(lcdWR=53), dict(lcdReset="38+1")]:
            try:
                layout(**bad)
            except ValueError:
                continue
            raise AssertionError(f"Invalid wiring accepted: {bad}")


def verify(docs):
    check_drivers()
    pins = Pins.read()
    out = docs / "wiring05"
    guide = (docs / "wiring05.md").read_text(encoding="utf-8")
    assert guide == render_guide(pins)
    verify_guide_and_pdf(guide, out / "windbridge05.pdf", pins)
    assert {p.stem for p in out.glob("*.png")} == set(PAGES)
    for name in PAGES:
        with Image.open(out / (name + ".png")) as png:
            assert png.format == "PNG" and png.width == 2400 and 1690 <= png.height <= 1700
            png.verify()
    alternate_layout()
    print(f"Verified {pins.code}, 12 PNGs, guide, bookmarked PDF, alternate layout and 9 invalid maps.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--docs", type=Path, default=DOCS)
    verify(parser.parse_args().docs)
