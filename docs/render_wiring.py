"""Regenerate wiring.pdf and both PNG files next to this script.

Install ReportLab with pip and put Poppler's pdftoppm on PATH.
Run python docs/render_wiring.py from the repository root.
The embedded Bitstream Vera fonts ship with ReportLab.
"""

from math import cos, pi, sin
from pathlib import Path
from shutil import which
from subprocess import run

import reportlab
from reportlab.lib.colors import HexColor
from reportlab.lib.pagesizes import A4, landscape
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.pdfgen.canvas import Canvas

OUT = Path(__file__).resolve().parent
PAGE = landscape(A4)
# Diagram coordinates are measured from the top left, in a 1200-unit wide view.
SCALE = PAGE[0] / 1200
HEIGHT = PAGE[1] / SCALE
INK = "#102F49"
MUTED = "#425F72"
TEAL = "#00766D"
BORDER = "#B9CCD5"
CLOUD = "#F0F5F8"
WHITE = "#FFFFFF"
RED = "#C0383E"
BLACK = "#23303A"
YELLOW = "#C78B00"
GREEN = "#028460"
BLUE = "#2164BD"
VIOLET = "#6844A2"
ORANGE = "#A94515"

WIKI = "https://wiki.dfrobot.com/"
SOURCES = {
    "SEN0482": WIKI + "sen0482/",
    "SEN0483": WIKI + "sen0483/",
    "SEN0170": WIKI + "sen0170/",
    "Address setup": WIKI + "sen0483/docs/20112",
    "Analog example": WIKI + "sen0170/docs/18076",
    "DFR0845": WIKI + "dfr0845/",
    "Gravity cable": WIKI + "sen0658/docs/21685",
    "Adapter power": WIKI + "dfr0845/docs/17971",
    "Schematic": "https://dfimg.dfrobot.com/wiki/17659/"
                 "DFR0845_gravity-activate-isolated-rs485-to-uart-module_schematics_V1.0.pdf",
    "Mega pinout": "https://docs.arduino.cc/resources/pinouts/A000067-full-pinout.pdf",
    "RS-485 cabling": "https://www.ti.com/lit/an/slla272d/slla272d.pdf",
    "Short lines": "https://www.ti.com/lit/an/snla049b/snla049b.pdf",
}


class Sheet:
    def __init__(self, pdf):
        self.pdf = pdf
        pdf.saveState()
        pdf.scale(SCALE, SCALE)
        pdf.setLineCap(1)
        pdf.setLineJoin(1)

    def box(self, x, y, w, h, fill, edge=None, radius=0):
        self.pdf.setFillColor(HexColor(fill))
        if edge:
            self.pdf.setStrokeColor(HexColor(edge))
            self.pdf.setLineWidth(1.3)
        self.pdf.roundRect(x, HEIGHT - y - h, w, h, radius,
                           stroke=bool(edge), fill=True)

    def line(self, color, width, *points, dashed=False):
        self.pdf.setStrokeColor(HexColor(color))
        self.pdf.setLineWidth(width)
        self.pdf.setDash([4, 4] if dashed else [])
        path = self.pdf.beginPath()
        x, y = points[0]
        path.moveTo(x, HEIGHT - y)
        for x, y in points[1:]:
            path.lineTo(x, HEIGHT - y)
        self.pdf.drawPath(path)
        self.pdf.setDash([])

    def label(self, x, y, text, size=15, color=INK, align="left", bold=False, limit=None):
        font = "VeraBold" if bold else "Vera"
        width = pdfmetrics.stringWidth(text, font, size)
        if limit and width > limit:
            raise ValueError(f"Text wider than {limit} units ({width:.1f}): {text}")
        x -= width * {"left": 0, "center": 0.5, "right": 1}[align]
        self.pdf.setFont(font, size)
        self.pdf.setFillColor(HexColor(color))
        self.pdf.drawString(x, HEIGHT - y, text)
        return width

    def dot(self, x, y, color, radius=5.1, hollow=False):
        self.pdf.setFillColor(HexColor(WHITE if hollow else color))
        self.pdf.setStrokeColor(HexColor(color))
        self.pdf.setLineWidth(2.4)
        self.pdf.circle(x, HEIGHT - y, radius, fill=True, stroke=hollow)

    def wire(self, color, *points):
        # The white underlay breaks earlier lines at unconnected crossings.
        self.line(WHITE, 9.5, *points)
        self.line(color, 3.5, *points)

    def arrow(self, x, y, color, sign=1):
        self.line(color, 2.8, (x - sign * 7, y - 5), (x, y), (x - sign * 7, y + 5))

    def cross(self, x, y, color=MUTED):
        self.line(color, 2, (x - 4, y - 4), (x + 4, y + 4))
        self.line(color, 2, (x - 4, y + 4), (x + 4, y - 4))

    def component(self, x, y, width, height, title, icon, tag=""):
        self.box(x, y, width, height, CLOUD, BORDER, 6)
        self.box(x + 1, y + 1, width - 2, 47, WHITE, radius=5)
        self.line(BORDER, 1.1, (x + 1, y + 48), (x + width - 1, y + 48))
        tag_width = self.label(x + width - 14, y + 30, tag, 12.5, TEAL, "right", True)
        self.label(x + 53, y + 31, title, 17.7, bold=True, limit=width - 74 - tag_width)
        x, y = x + 27, y + 26
        if icon == "vane":
            self.line(TEAL, 2, (x - 18, y), (x + 18, y), (x + 18, y - 8),
                      (x + 9, y), (x + 18, y + 8), (x + 18, y))
            self.arrow(x - 18, y, TEAL, -1)
            self.line(TEAL, 2, (x, y), (x, y + 11))
            self.dot(x, y, TEAL, 3, True)
        elif icon == "cups":
            for angle in [-pi / 2, pi / 6, 5 * pi / 6]:
                tip = x + 14 * cos(angle), y + 14 * sin(angle)
                self.line(TEAL, 2, (x, y), tip)
                self.dot(*tip, TEAL, 4, True)
            self.dot(x, y, TEAL, 3)
        elif icon == "cpu":
            self.box(x - 11, y - 10, 22, 20, WHITE, TEAL, 2)
            for i in [-6, 0, 6]:
                for side in [-1, 1]:
                    self.line(TEAL, 1.8, (x + i, y + 10 * side), (x + i, y + 14 * side))
                    self.line(TEAL, 1.8, (x + 11 * side, y + i), (x + 15 * side, y + i))
            self.dot(x - 5, y - 4, TEAL, 1.8)
        elif icon == "link":
            for sign in [-1, 1]:
                self.line(TEAL, 2, (x - 13, y + sign * 5), (x + 13, y + sign * 5))
                self.arrow(x + 13 * sign, y + 5 * sign, TEAL, sign)

    def header(self, number, name, title):
        self.pdf.bookmarkPage(name)
        self.pdf.addOutlineEntry(title, name)
        self.box(44, 29, 24, 6, TEAL)
        self.box(71, 29, 10, 6, YELLOW)
        self.label(94, 37, "ARDUINO BOAT   /   WIND INSTRUMENTS", 13, TEAL, bold=True)
        self.label(1156, 37, f"DRAFT   /   {name}   /   {number:02}", 14, MUTED, "right", True)
        self.label(44, 84, title, 32, bold=True, limit=1112)
        self.label(45, 116, "DFR0845 automatic direction. 5 V Mega 2560 shown. "
                   "On a 5 V Uno R3, use D3 for T and D2 for R.", 17.2, MUTED, limit=1110)
        self.line(BORDER, 1.3, (44, 137), (1156, 137))

    def notice(self, heading, text):
        self.box(44, 540, 1112, 47, "#FFF2DD", radius=4)
        self.box(44, 540, 4, 47, ORANGE)
        width = self.label(61, 570, heading, 15.8, ORANGE, bold=True)
        self.label(75 + width, 570, text, 15.5, limit=1060 - width)

    def note(self, column, title, message):
        x = 44 + column * 379
        self.label(x, 625, title, 17.5, bold=True, limit=354)
        row, y = "", 652
        for word in message.split():
            trial = (row + " " + word).strip()
            if pdfmetrics.stringWidth(trial, "Vera", 15) > 354:
                self.label(x, y, row, 15, MUTED)
                y += 21
                row = word
            else:
                row = trial
        if y > 779:
            raise ValueError(f"Text too tall: {title}")
        self.label(x, y, row, 15, MUTED)

    def footer(self, number, references):
        self.line(BORDER, 1.2, (44, 794), (1156, 794))
        x = 60 + self.label(44, 821, "REFERENCES", 12.2, MUTED, bold=True)
        for key in references:
            width = self.label(x, 821, key, 13.1, TEAL)
            self.line("#93BAB7", 0.85, (x, 824), (x + width, 824))
            self.pdf.linkURL(SOURCES[key], (x, HEIGHT - 829, x + width, HEIGHT - 803),
                             relative=1, thickness=0)
            x += width + 21
        if x > 1090:
            raise ValueError("Too many footer references")
        self.label(1156, 822, f"{number}  /  2", 14, INK, "right", True)
        self.pdf.restoreState()
        self.pdf.showPage()

    def sensor_leads(self, y, rows):
        for name, role, color in rows:
            self.label(940, y + 5, name)
            self.label(1139, y + 5, role, 15, INK, "right", True)
            self.dot(923, y, color, hollow=True)
            y += 28

    def common_wiring(self, analog=False):
        self.component(44, 154, 205, 352 if analog else 269, "Mega 2560", "cpu")
        self.component(375, 154, 261, 174, "DFR0845", "link", "ISOLATED")
        self.line("#85A9B3", 1.5, (503, 209), (503, 321), dashed=True)
        # The DFR0845's T and R labels denote the host transmit and receive pins.
        serial = [
            ("D18  /  TX1", "Green", "T   ·   1", "A   (+)", GREEN),
            ("D19  /  RX1", "Blue", "R   ·   2", "B   (−)", BLUE),
            ("GND", "Black", "−   ·   3", "GND", BLACK),
            ("5V", "Red", "+   ·   4", "12V   NC", RED),
        ]
        for index, (pin, wire_name, logic, field, color) in enumerate(serial):
            y = 222 + index * 28
            self.label(231, y + 5, pin, 15.5, INK, "right", True)
            self.label(391, y + 5, logic, bold=True)
            self.label(619, y + 5, field, 15, INK if index < 3 else MUTED, "right", True)
            self.wire(color, (249, y), (375, y))
            self.dot(249, y, color, hollow=True)
            self.dot(375, y, color, hollow=True)
            self.label(312, y - 5, wire_name, 12.8, MUTED, "center")
        self.arrow(355, 222, GREEN)
        self.arrow(269, 250, BLUE, -1)
        self.cross(636, 306)
        self.line(BORDER, 1, (59, 327), (233, 327))
        self.label(60, 350, "USB serial monitor", 15, bold=True, limit=173)
        self.label(60, 374, "115200 baud", 15, MUTED)
        self.label(60, 400, "Newline enabled", 15, TEAL)
        self.component(923, 154, 233, 174, "SEN0482", "vane", "ID 2")
        self.label(779, 195, "RS-485   /   9600  8N1", 13.5, TEAL, "center", True)
        for y, color in [(222, YELLOW), (250, GREEN), (278, BLACK)]:
            self.wire(color, (636, y), (923, y))
            self.dot(636, y, color, hollow=True)
        self.box(375, 348, 261, 78, WHITE, BORDER, 6)
        self.label(390, 376, "12 V DC supply", 17, bold=True)
        self.label(390, 403, "Regulated, floating", 14.7, MUTED, limit=164)
        self.label(620, 376, "0 V", 15, BLACK, "right", True)
        self.label(620, 410, "+12 V", 15, RED, "right", True)
        for y, x, color in [(371, 812, BLACK), (405, 864, RED)]:
            self.wire(color, (636, y), (x, y))
            self.dot(636, y, color, hollow=True)
        self.box(656, 399, 32, 12, WHITE, RED, 1)
        self.line(RED, 1.4, (656, 405), (688, 405))
        self.label(672, 392, "F1", 12.9, RED, "center", True)
        # Branch vertical lines over horizontal lines. Only dots are connections.
        if not analog:
            for x, y, end, color in [(710, 222, 496, YELLOW), (761, 250, 468, GREEN)]:
                self.wire(color, (x, y), (x, end), (923, end))
                self.dot(x, y, color)
        self.wire(BLACK, (812, 278), (812, 440), (923, 440))
        self.dot(812, 278, BLACK)
        self.dot(812, 371, BLACK)
        self.wire(RED, (923, 306), (864, 306), (864, 412), (923, 412))
        self.dot(864, 405, RED)
        self.sensor_leads(222, [("Yellow", "A / +", YELLOW), ("Green", "B / −", GREEN),
                                ("Black", "0 V", BLACK), ("Red", "+12 V", RED)])

    def digital(self):
        self.header(1, "DigitalWind", "A   /   Wind speed and direction on one RS-485 bus")
        self.common_wiring()
        self.component(923, 344, 233, 174, "SEN0483", "cups", "ID 3")
        self.sensor_leads(412, [("Red", "+12 V", RED), ("Black", "0 V", BLACK),
                                ("Green", "B / −", GREEN), ("Yellow", "A / +", YELLOW)])
        self.label(44, 458, "JUNCTIONS", 13, MUTED, bold=True)
        self.line(TEAL, 3, (48, 486), (84, 486))
        self.line(TEAL, 3, (66, 475), (66, 497))
        self.dot(66, 486, TEAL)
        self.label(97, 492, "Join at a dot")
        self.line(RED, 3.3, (241, 486), (277, 486))
        self.wire(GREEN, (259, 475), (259, 497))
        self.label(290, 492, "Gap = no connection")
        self.cross(483, 486)
        self.label(501, 492, "NC = leave open")
        self.notice("Both ship at ID 2", "Connect only the SEN0483 until it answers at ID 3. "
                    "See the README before joining the pair.")
        self.note(0, "Power and isolation",
                  "Both sensors accept 7-24 V. Size fuse F1 for the load and leads. "
                  "Join both black wires to 0 V and field GND. Keep Arduino GND separate. "
                  "Leave both adapter 12V connections unused. Switch off USB and 12 V before rewiring.")
        self.note(1, "Assign the speed address",
                  "Connect the SEN0483 alone. Send SPEED2. After a valid reading, send SET SPEED 3 "
                  "on one line. Cycle sensor power. Send SPEED3 to verify. "
                  "Once wired as shown, restart DigitalWind to read both sensors.")
        self.note(2, "RS-485 pair and vane",
                  "For short bench leads, start with S1 off. On a long 120 Ω twisted pair, "
                  "keep taps short. Terminate both ends only. Count the 120 Ω from S1 if enabled. "
                  "DigitalWind defaults to V2. Select V1 for a 16-sector vane.")
        self.footer(1, ["SEN0483", "SEN0482", "DFR0845", "Gravity cable", "Address setup",
                        "Schematic", "RS-485 cabling", "Short lines"])

    def analog(self):
        self.header(2, "AnalogWind", "B   /   Analog wind speed and an RS-485 vane")
        self.common_wiring(analog=True)
        self.component(923, 344, 233, 174, "SEN0170", "cups", "A0")
        self.line(BLUE, 3.2, (897, 496), (923, 496))
        self.cross(894, 496, BLUE)
        self.line(BORDER, 1, (59, 415), (233, 415))
        self.label(231, 445, "GND", 15, BLACK, "right", True)
        self.label(231, 473, "A0", 15, INK, "right", True)
        self.wire(BLACK, (249, 440), (812, 440))
        self.dot(812, 440, BLACK)
        self.dot(249, 440, BLACK, hollow=True)
        self.wire(VIOLET, (249, 468), (500, 468))
        self.dot(249, 468, VIOLET, hollow=True)
        self.wire(YELLOW, (500, 468), (923, 468))
        self.box(456, 457, 88, 22, WHITE, INK, 1)
        self.label(500, 473, "10 kΩ", 14.5, INK, "center", True)
        self.wire(VIOLET, (353, 468), (353, 502), (459, 502))
        self.dot(353, 468, VIOLET)
        self.wire(BLACK, (541, 502), (622, 502), (622, 440))
        self.dot(622, 440, BLACK)
        self.box(459, 491, 82, 22, WHITE, INK, 1)
        self.label(500, 507, "20 kΩ", 14.5, INK, "center", True)
        self.label(725, 434, "Shared 0 V", 13.6, BLACK, "center")
        self.label(750, 491, "Analog voltage", 13.6, MUTED, "center")
        self.sensor_leads(412, [("Red", "+12 V", RED), ("Black", "0 V", BLACK),
                                ("Yellow", "0-5 V", YELLOW), ("Blue", "Insulate", BLUE)])
        self.notice("Check yellow leads", "SEN0170 goes through the divider to A0. "
                    "SEN0482 goes to A. Dots join wires. Gaps separate them.")
        self.note(0, "Shared return",
                  "Use 12 V for both sensors. Fit F1 for the leads and load. "
                  "Join 0 V to Arduino GND for A0. This bypasses adapter isolation. "
                  "Leave both adapter 12V connections unused. Switch off USB and 12 V before rewiring.")
        self.note(1, "Divider at the Arduino",
                  "Fit 1% resistors, 10 kΩ from yellow to A0 and 20 kΩ from A0 to GND. "
                  "Insulate blue separately. Check with a meter before connecting A0. "
                  "5 V on yellow gives 3.33 V at A0. Keep 12 V away from A0.")
        self.note(2, "Read both sensors",
                  "AnalogWind reads A0 and the vane at ID 2 on startup. Set ADC_REF_V "
                  "to the measured 5 V rail. Speed in m/s equals 6 times sensor volts. "
                  "V2 is the default. Select V1 for the older 16-sector vane.")
        self.footer(2, ["SEN0170", "Analog example", "SEN0482", "DFR0845", "Gravity cable",
                        "Adapter power", "Mega pinout"])


def render():
    poppler = which("pdftoppm")
    if not poppler:
        raise SystemExit("Install Poppler and add pdftoppm to PATH.")
    fonts = Path(reportlab.__file__).resolve().parent / "fonts"
    for name, file in [("Vera", "Vera.ttf"), ("VeraBold", "VeraBd.ttf")]:
        pdfmetrics.registerFont(TTFont(name, str(fonts / file)))
    path = OUT / "wiring.pdf"
    pdf = Canvas(str(path), pagesize=PAGE, invariant=1)
    pdf.setTitle("Arduino Boat | Draft wind sensor wiring")
    pdf.setAuthor("Arduino Boat")
    Sheet(pdf).digital()
    Sheet(pdf).analog()
    pdf.save()
    for number, name in enumerate(["digital-wind", "analog-wind"], start=1):
        run([poppler, "-png", "-f", str(number), "-l", str(number), "-singlefile",
             "-scale-to", "2400", str(path), str(OUT / name)], check=True)


if __name__ == "__main__":
    render()
