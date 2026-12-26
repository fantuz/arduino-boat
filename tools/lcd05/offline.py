"""Package the tested WindBridge05 simulator with its matching local documents."""
import argparse
from pathlib import Path
import re
from zipfile import ZIP_DEFLATED, ZipFile

from arduino_kit import add_sketchbook, dependencies
from offline_guide import render_guide
from windows_kit import add_windows

ROOT = Path(__file__).resolve().parents[2]
ENTRY = "WindBridge05-simulator.html"
PDF = "wiring05/windbridge05.pdf"


def offline_bench(markdown_text):
    """Retarget the source record to files that exist inside the archive."""
    targets = {
        "windbridge05.md": "START.html",
        "wiring05.md": "../wiring05.html",
        "wiring05/windbridge05.pdf": "../wiring05/windbridge05.pdf",
        "wiring05/checklist.png": "../wiring05/checklist.png",
        "firmware-recovery.md": "START.html#backup",
        "../examples/WindBridge05/Pins.h": "WindBridge05/Pins.h",
    }
    for source, target in targets.items():
        markdown_text = markdown_text.replace(f"]({source})", f"]({target})")
    return markdown_text


def offline_page(page):
    # Only change the page markup. Keep the tested firmware, scripts and revision.
    markup, separator, scripts = page.partition("<script>")
    if not separator or '<script src=' in page:
        raise ValueError("Expected a bundled simulator")
    markup = markup.replace('href="https://fantuz.github.io/arduino-boat/wiring05/',
                            'href="wiring05/')
    markup = markup.replace("</title>", " · Offline</title>", 1)
    # The extracted kit links to its bundled Arduino sources in the footer.
    markup = re.sub(r'<a id="projectSource"[^>]*>.*?</a>', "", markup, flags=re.S)

    # Neither ZIP is needed once extracted. Link to the local previews instead.
    for control, target, label, icon in [
        ("offlineZip", "lcd05.png", "LCD pages", "grid"),
        ("wiringGuide", "wiring05.html", "Wiring guide ↗", None),
        ("wiringZip", PDF, "All 12 sheets (PDF)", "document"),
        ("toolsSource", "Arduino/START.html", "Arduino sketch and libraries ↗", None),
    ]:
        style = ' class="resourceAction"' if icon else ""
        svg = f'<svg aria-hidden="true"><use href="#{icon}"/></svg>' if icon else ""
        link = f'<a{style} href="{target}" target="_blank" rel="noopener">{svg}{label}</a>'
        markup, count = re.subn(rf'<a id="{control}"[^>]*>.*?</a>', link, markup, flags=re.S)
        if count != 1:
            raise ValueError(f"Expected one simulator control named {control}")
    return markup + separator + scripts


def package(docs, output, cache, fetch):
    libraries = dependencies(cache, fetch)
    page = offline_page((docs / ENTRY).read_text(encoding="utf-8"))
    guide = render_guide((docs / "wiring05.md").read_text(encoding="utf-8"))
    drawings = sorted(p.relative_to(docs).as_posix() for p in (docs / "wiring05").glob("*.png"))
    if len(drawings) != 12:
        raise ValueError("Expected twelve generated wiring sheets")
    images = [f"lcd05/{name}.png" for name in ("wind", "navigation", "motion", "diagnostics")]
    output.parent.mkdir(parents=True, exist_ok=True)
    with ZipFile(output, "w", compression=ZIP_DEFLATED) as archive:
        archive.writestr(ENTRY, page)
        archive.writestr("wiring05.html", guide)
        for name in ["lcd05.png", *images, PDF, *drawings]:
            archive.write(docs / name, name)
        add_sketchbook(archive, libraries)
        archive.writestr("Arduino/BENCH.md", offline_bench(
            (docs / "bench05.md").read_text(encoding="utf-8")))
        add_windows(archive, cache, fetch)
    print(f"Packaged {output} with simulator, LCDs, wiring, sketchbook, Windows tools and USB drivers.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--docs", type=Path, default=ROOT / "docs")
    parser.add_argument("--out", type=Path, default=ROOT / "build/lcd05/WindBridge05-offline.zip")
    parser.add_argument("--cache", type=Path, default=ROOT / "build/arduino-kit")
    parser.add_argument("--fetch", action="store_true", help="Download missing pinned libraries and tools")
    args = parser.parse_args()
    package(args.docs, args.out, args.cache, args.fetch)
