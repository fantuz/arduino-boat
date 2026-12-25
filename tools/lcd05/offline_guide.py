"""Turn the generated v0.5 wiring guide into a page for the extracted ZIP."""
import re
from xml.etree import ElementTree as ET

import markdown


HEAD = """<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta http-equiv="Content-Security-Policy" content="default-src 'none'; img-src 'self' file:; style-src 'unsafe-inline'; base-uri 'none'">
<title>WindBridge 0.5 · Mega 2560 wiring guide</title>
<style>
body{margin:0;background:#eff3f5;color:#162b39;font:16px/1.6 "Segoe UI",system-ui,sans-serif}
main{max-width:52rem;margin:auto;padding:clamp(1rem,5vw,3rem);background:white;overflow-wrap:anywhere}
h1,h2,h3{line-height:1.25;letter-spacing:-.025em;break-after:avoid}
h1{margin-top:0;font-size:clamp(1.6rem,5vw,2.2rem)}
h2{margin-top:2em;padding-top:.9em;border-top:1px solid #dce3e8}
a{color:#095fc0;text-underline-offset:3px}
img{display:block;width:100%;height:auto}
code{background:#eff3f5;padding:.1em .25em;border-radius:4px}
pre{white-space:pre-wrap}
table{width:100%;border-collapse:collapse;font-size:.92em;text-align:left}
td,th{border:1px solid #dce3e8;padding:.5em;vertical-align:top}
th{background:#e9f2ff}
tr,img{break-inside:avoid}
@media print{body{font-size:10pt;background:white}main{max-width:none;padding:0}a{color:inherit}}
</style>
</head>
<body>
"""


def render_guide(markdown_text: str) -> str:
    body = markdown.markdown(markdown_text, extensions=["tables", "fenced_code"])
    main = ET.fromstring(f"<main>{body}</main>")

    # Keep reference names in the prose, but only link to files in the bundle.
    for link in main.iter("a"):
        if not re.fullmatch(r"wiring05/(?:[\w-]+\.png|windbridge05\.pdf)", link.get("href", "")):
            link.tag = "span"
            link.attrib.clear()

    # Drop unavailable actions from the guide's dot-separated navigation rows.
    for row in main.findall("p"):
        if len(row) > 1 and not row.text and not row[-1].tail and all(
                child.tail == " · " for child in row[:-1]):
            for item in row.findall("span"):
                row.remove(item)
            if len(row):
                row[-1].tail = None

        # Make the overview clickable at full resolution like the other sheets.
        if len(row) == 1 and row[0].tag == "img":
            image = row[0]
            row.remove(image)
            ET.SubElement(row, "a", href=image.attrib["src"]).append(image)

    return HEAD + ET.tostring(main, encoding="unicode", method="html") + "\n</body></html>\n"
