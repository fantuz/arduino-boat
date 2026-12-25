"""Render the WindBridge05 bench sheets with ReportLab and Poppler.

Run python docs/render_bridge05.py from the repository root.
The earlier renderers and their output files stay unchanged.
"""
from pathlib import Path
from shutil import which
from subprocess import run
from string import Template

import reportlab
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.pdfgen.canvas import Canvas

from render_bridge import Bridge, LINKS
from pins05 import Pins
from render_wiring import (BLACK, BLUE, BORDER, CLOUD, GREEN, HEIGHT, INK, MUTED,
                           ORANGE, PAGE, RED, TEAL, VIOLET, WHITE, YELLOW)

DOCS = Path(__file__).resolve().parent
PAGES = ("ports", "lcd", "controls", "motion", "digital", "analog", "manual",
         "manual-analog", "nmea", "can", "bench", "checklist")
REFS = {
    **LINKS,
    "UTFT bus": "https://www.caldirac.com/pic32/Henning_Karlsen/UTFT_Requirements.pdf#page=2",
    "UTFT API": "https://www.prometec.net/wp-content/uploads/2017/02/UTFT.pdf",
    "Mega schematic": "https://docs.arduino.cc/resources/schematics/A000067-schematics.pdf",
    "LSM9DS1": "https://www.st.com/resource/en/datasheet/lsm9ds1.pdf#page=28",
    "I2C translation": "https://www.ti.com/lit/ds/symlink/pca9306.pdf",
}


class Panel(Bridge):
    def __init__(self, pdf, number, pins):
        super().__init__(pdf)
        self.pins = pins
        self.number = number
        self.name = PAGES[number - 1]

    def start(self, title, subtitle):
        self.pdf.bookmarkPage(self.name)
        self.pdf.addOutlineEntry(title, self.name)
        self.box(44, 29, 24, 6, TEAL)
        self.box(71, 29, 10, 6, YELLOW)
        self.label(94, 37, "ARDUINO BOAT   /   WINDBRIDGE 05", 13, TEAL, bold=True)
        self.label(1156, 37, f"PIN MAP {self.pins.code}   /   BENCH DRAFT   /   MEGA 2560   /   {self.number:02}",
                   14, MUTED, "right", True)
        self.label(44, 84, title, 31, bold=True, limit=1112)
        if self.name == "can":
            subtitle = "BW_CAN=1  /  BW_SPI_CLEAR=1  /  Verified identity and free SPI pins required  /  250 kbit/s"
        self.label(45, 116, subtitle, 16.5, MUTED, limit=1110)
        self.line(BORDER, 1.3, (44, 137), (1156, 137))

    def end(self, warning, notes, sources=()):
        if self.name == "can":
            warning = ("Leave CAN off initially", f"Check touch, SD, D50-D53 and CAN CS on {self.pins.canCS}. Reserve D53 for hardware SS.")
            notes = [notes[0], notes[1],
                     ("Dedicated bench only", "Use a second active node and one power tee. With power off, expect about 60 Ω across H and L. Check address claim and independently decode PGN 130306. No autopilot or vessel connection.")]
        self.notice(*warning)
        for index, (title, body) in enumerate(notes):
            self.note(index, title, body)
        self.line(BORDER, 1.2, (44, 794), (1156, 794))
        x = 60 + self.label(44, 821, "REFERENCES", 12.2, MUTED, bold=True)
        for name in ("Mega pinout", *sources):
            w = self.label(x, 821, name, 13.1, TEAL)
            self.line("#93BAB7", 0.85, (x, 824), (x + w, 824))
            self.pdf.linkURL(REFS[name], (x, HEIGHT - 829, x + w, HEIGHT - 803),
                             relative=1, thickness=0)
            x += w + 20
        if x > 1045:
            raise ValueError("Too many source links")
        self.label(1156, 822, f"{self.number:02}  /  {len(PAGES):02}", 14, INK, "right", True)
        self.pdf.restoreState()
        self.pdf.showPage()

    def ports(self):
        p = self.pins
        self.start("WindBridge05  /  Mega 2560 connection map",
                   "Each line represents a cable or interface. Numbers point to the detailed sheets. Fit one wind sensor option.")
        self.panel(44, 155, 269, 156, "Wind sensors", "05-08")
        self.panel(44, 326, 269, 195, "NMEA 0183", "09")
        self.panel(436, 155, 328, 366, "Mega 2560", "5 V LOGIC")
        self.panel(889, 155, 267, 110, "Colour TFT", "02")
        self.panel(889, 278, 267, 129, "Controls", "03")
        self.panel(889, 421, 267, 100, "Motion", "04")
        for y, left, right, color, arrow, caption in [
                (235, "RS-485 adapter", "D16 / D17", TEAL, 2, "Serial2"),
                (280, "SEN0170 divider", p.cups, VIOLET, 1, "Analog only"),
                (404, "Isolated listener", "D15", BLUE, 1, "RX3"),
                (458, "Isolated talker", "D14", BLUE, -1, "TX3 option")]:
            self.row(313, 436, y, left, right, color, arrow, caption)
        for y, left, right, color, arrow, caption in [
                (235, "D22-D37 + control", "Shield + LCD", TEAL, 1, "Parallel"),
                (345, f"{p.encoderA} / {p.encoderB}", "Encoder A / B", VIOLET, -1, "Contacts"),
                (384, p.pageButton, "Page button", VIOLET, -1, "Press"),
                (493, "D20 / D21", "Level shift + IMU", TEAL, 2, "I2C")]:
            self.row(764, 889, y, left, right, color, arrow, caption)
        self.separator(456, 740, 298)
        self.label(453, 346, "USB  /  115200", 15.2, INK, bold=True)
        self.mark(512, 377, "See sheet 11", TEAL)
        self.separator(456, 657, 388)
        self.mark(179, 496, "Separate circuits, 4800 8N1")
        self.end(("Before applying power", "Remove the old D22 strap, D18/D19 sensor leads and any D16 talker."), [
            ("Choose only one wind sheet", f"Automatic adapter with digital or analog cups, sheets 05 or 06. Manual {p.manualDE} adapter, sheets 07 or 08. RS-485 uses Serial2. Leave the old Serial1 sensor leads disconnected."),
            ("Check the shield first", f"Trace every occupied pin including touch, SD and backlight. Hold CAN off until SPI is cleared on the actual shield. Keep {p.service} open during normal use. Never ground D22."),
            ("Use a spare on the bench", "Start with USB only. Add one interface at a time with all power removed. Continue to sheet 10 for optional CAN and sheet 12 for a checklist. Leave steering disconnected.")],
            ["UTFT bus", "LSM9DS1", "0183 interfaces"])

    def lcd(self):
        p = self.pins
        self.start("Colour display  /  standard Mega UTFT bus",
                   "BW_DISPLAY=1    /    CTE32HR, ILI9481, 480 × 320    /    Signal names below refer to a verified Mega shield.")
        for k, (left, right, title) in enumerate([
                ("Mega", "High byte", "PORT A"), ("Mega", "Low byte", "PORT C")]):
            x = 44 + k * 373
            self.panel(x, 157, 350, 360, f"{left}   /   {right}", title)
            for i in range(8):
                y = 230 + i*37
                pin = 22+i if k == 0 else 37-i
                bit = 8+i if k == 0 else i
                self.row(x+96, x+245, y, "D" + str(pin), "DB" + str(bit), TEAL if k == 0 else BLUE, 1)
        self.panel(790, 157, 366, 360, "Control lines", "UTFT")
        for i, (pin, signal) in enumerate([(p.lcdRS, "RS / D-C"), (p.lcdWR, "WR"),
                                           (p.lcdCS, "CS"), (p.lcdReset, "LCD RST")]):
            self.row(879, 1016, 230 + i*37, pin, signal, VIOLET, 1)
        self.separator(807, 1137, 372)
        self.label(973, 405, "Through the shield", 16.5, TEAL, "center", True)
        self.mark(973, 437, "Use verified level conversion,", limit=320)
        self.mark(973, 464, "ground, supply and backlight", limit=320)
        self.mark(973, 491, "circuits for this exact panel.", limit=320)
        self.end(("D22 drives DB8", "Remove the v0.4 service jumper. A short to GND can load a display data output."), [
            ("Read by signal name", "DB0 starts at D37. DB7 ends at D30. DB8 starts at D22. These are electrical nets. Never infer the physical LCD header order from this drawing."),
            ("Check logic and power", "Use a 5 V Mega-compatible shield for this panel. Keep raw 3.3 V LCD pins away from 5 V outputs. Verify the regulator and backlight load before powering. LCD reset is distinct from Mega RESET."),
            ("Check the whole shield", f"Trace the control lines, SD, touch and backlight. Remove conflicting accessories. Check that {p.pageButton}, {p.manualDE}, {p.cups}, {p.service}, the UARTs and I2C are free where needed.")],
            ["UTFT bus", "UTFT API", "Mega schematic"])

    def controls(self):
        p = self.pins
        def contact(pin):
            return {"D18": "D18 / TX1", "D19": "D19 / RX1"}.get(pin, pin)

        self.start("Rotary encoder and page button",
                   "BW_CONTROLS=1    /    Passive mechanical encoder and normally open switch    /    Logic ground only")
        self.panel(44, 158, 321, 359, "Mega 2560", "INPUT PULL-UPS")
        self.panel(678, 158, 478, 208, "Rotary encoder", "MECHANICAL")
        self.panel(678, 381, 478, 136, "Page button", "MOMENTARY")
        for y, left, right, col, hint in [
                (235, contact(p.encoderA), "A", TEAL, "Quadrature A"),
                (283, contact(p.encoderB), "B", BLUE, "Quadrature B"),
                (332, "GND", "C / common", BLACK, "Common"),
                (448, p.pageButton, "Switch contact", VIOLET, "LOW when pressed"),
                (491, "GND", "Switch return", BLACK, "Logic GND")]:
            self.row(365, 678, y, left, right, col, 0, hint)
        self.mark(205, 383, "Serial1 stays unused.")
        self.separator(63, 345, 407)
        for y in (235, 283, 448):
            self.dot(895, y, BLACK, 4, True)
            self.dot(1000, y, BLACK, 4, True)
            self.line(INK, 2.3, (900, y-1), (982, y-18))
        self.line(BLACK, 2.4, (1000, 239), (1000, 332), (895, 332))
        self.dot(895, 332, BLACK, 4, True)
        self.line(BLACK, 2.4, (1000, 452), (1000, 491), (895, 491))
        self.dot(895, 491, BLACK, 4, True)
        self.label(1020, 276, "A / B", 14.5, bold=True)
        self.label(1020, 303, "to C", 14.5, bold=True)
        self.end(("Remove Serial1 wiring", "No adapter or GPS TX may drive D18 or D19. Keep powered encoders off this circuit."), [
            ("Identify the contacts", "Unpowered, verify the common and both phases with a meter. Pin order differs by part. A closes to C during rotation. B closes to C at a different point. No VCC connection is needed."),
            ("Check the switch", f"Use the encoder's separate push contacts or a separate button. Confirm an open circuit at rest and continuity to GND when pressed. {p.pageButton} is a local control. Keep vessel actuators disconnected."),
            ("Test the knob", "The knob changes a display reference and the button changes pages. Check both directions one slow click at a time. If reversed, power down and exchange only the two phase leads.")],
            ["Mega schematic"])

    def motion(self):
        self.start("Motion sensor  /  I2C level translation",
                   "BW_MOTION=1    /    LSM9DS1 breakout with 3.3 V logic    /    Use one common logic ground")
        self.panel(44, 155, 217, 259, "Mega 2560")
        self.panel(400, 155, 382, 259, "I2C translator", "BIDIRECTIONAL")
        self.panel(914, 155, 242, 259, "LSM9DS1", "3.3 V")
        for i, (a,b,c,d,col,arrow) in enumerate([
                ("D20 / SDA", "HV1 / SDA", "LV1 / SDA", "SDA", TEAL, 2),
                ("D21 / SCL", "HV2 / SCL", "LV2 / SCL", "SCL", BLUE, 2),
                ("5V", "HV supply", "LV supply", "VCC / 3V3", RED, 0),
                ("GND", "GND", "GND", "GND", BLACK, 0)]):
            y = 234 + i*48
            self.row(261, 400, y, a, b, col, arrow)
            self.row(782, 914, y, c, d, ORANGE if i == 2 else col, arrow)
        self.line("#7299A6", 1.8, (591, 218), (591, 348), dashed=True)
        self.line(BLACK, 2, (469, 378), (716, 378))
        self.panel(44, 427, 611, 93, "Regulated 3.3 V supply", "CHECK LOAD")
        self.label(124, 500, "0 V to logic GND", 15, BLACK, bold=True)
        self.dot(90, 495, BLACK, hollow=True)
        self.line(BLACK, 2.5, (86, 495), (30, 495), (30, 423), (319, 423), (319, 378))
        self.dot(319, 378, BLACK)
        self.label(636, 500, "3.3 V", 15, INK, "right", True)
        self.wire(ORANGE, (655, 495), (852, 495), (852, 330))
        self.dot(655, 495, ORANGE, hollow=True)
        self.dot(852, 330, ORANGE)
        self.label(990, 460, "I2C mode", 16, TEAL, "center", True)
        self.mark(990, 483, "CS_AG and CS_M HIGH", MUTED, 252)
        self.mark(990, 506, "at the 3.3 V side", MUTED)
        self.end(("Keep 5 V off the sensor", "Fit suitable pull-ups on each voltage side. The level translator shares GND across both sides."), [
            ("Check breakout straps", "Default 7-bit addresses are 0x6B for acceleration and gyro and 0x1E for magnetometer. Verify SDO straps and chip selects per the breakout schematic before connecting power."),
            ("Check translator power", "Use a complete bidirectional I2C module. Verify supply pins, enable wiring and existing pull-ups. LV needs a real 3.3 V source. A translator does not generate sensor power."),
            ("Test orientation", "Mount away from magnets, power wires and loudspeakers. Check pitch and roll signs by hand. Magnetic heading needs alignment and calibration. Keep it out of steering control.")],
            ["LSM9DS1", "I2C translation", "Mega schematic"])

    # Keep the four diagrams on the same pin mapping. Earlier renderers draw
    # these two UART labels directly inside common_wiring() and manual_bus().
    sensor_pins = None

    def label(self, x, y, text, *args, **kwargs):
        # Adapt the inherited v0.4 primitives at their call sites. Do not
        # replace pin numbers in arbitrary text or in historical warnings.
        if self.name == "can" and text == "D53 / SS":
            text = f"{self.pins.canCS} / CS"
        if self.sensor_pins is not None:
            pin = " ".join(text.split())
            if pin in ("D18 / TX1", "D19 / RX1"):
                text = "D16 / TX2" if pin == "D18 / TX1" else "D17 / RX2"
                self.sensor_pins.append(text)
            elif text == "Newline enabled":
                text = f"{self.pins.manualDE} unused"
            elif text == "D7":
                text = self.pins.manualDE
            elif text == "R1 holds D7 low":
                text = f"R1 holds {self.pins.manualDE} low"
            elif text == "Regulated, floating" and self.name == "analog":
                text = "Regulated DC"
        return super().label(x, y, text, *args, **kwargs)

    def sensors(self, analog, automatic):
        p = self.pins
        source = "Analog" if analog else "Digital"
        adapter = "automatic RS-485" if automatic else f"manual RS-485 on {p.manualDE}"
        de = "-1" if automatic else p.manualNumber
        self.start(f"{source} cups and vane  /  {adapter}",
                   f"BW_SOURCE={source}    /    BW_DE_PIN={de}    /    Serial2 at 9600 8N1    /    Disconnect power to rewire.")
        self.sensor_pins = []
        if automatic:
            self.common_wiring(analog)
        else:
            self.manual_bus(analog)
        if self.sensor_pins != ["D16 / TX2", "D17 / RX2"]:
            raise ValueError("Sensor UART pin labels need review")
        self.sensor_pins = None
        if automatic and analog:
            self.auto_divider()
        elif automatic:
            self.component(923, 344, 233, 174, "SEN0483", "cups", "ID 3")
            self.sensor_leads(412, [("Red", "+12 V", RED), ("Black", "0 V", BLACK),
                                    ("Green", "B / -", GREEN), ("Yellow", "A / +", YELLOW)])
            self.label(44, 462, "SERIAL2 ONLY", 13, TEAL, bold=True)
            self.label(44, 491, f"Encoder A = {p.encoderA}, B = {p.encoderB}.", 16, INK, bold=True)
        elif analog:
            self.manual_divider()

        if automatic:
            adapter_note = ("Check host labels", "On DFR0845, green T follows host TX2 and blue R follows RX2. Leave both 12 V terminals unused. On another automatic shield, verify 5 V logic and route DI to D16 and RO to D17.")
            power = (f"Shared return for {p.cups}", "Use a fused regulated supply. Connect both black leads and field GND to 0 V. Also join Arduino GND for the analog measurement. This bypasses adapter isolation.") if analog else (
                "Preserve isolation", "Use a floating 12 V sensor supply. Size F1 for the load and leads. Join both black leads and field GND to 0 V. Keep USB ground separate. Check existing bias and termination on the trunk.")
        else:
            adapter_note = ("DE and active-low /RE", f"Join only if supported. {p.manualDE} HIGH sends. Verify LOW at reset. R1 is a pull-down sized for these inputs. Check existing bias first. Keep {p.manualDE} clear of all shield outputs.")
            power = ("Shared return", "Use a non-isolated 5 V module on short bench leads only. Join both black leads and logic GND to sensor 0 V. Fit F1 at the regulated 12 V source for the leads and load. Keep 12 V off logic.")
        if analog:
            warning = ("Two yellow leads", "SEN0170 drives the 10 kΩ resistor. SEN0482 goes to A. A crossing with a gap is unconnected.")
            check = (f"Test {p.cups} before connecting", f"Fit 1% resistors near the Mega. Insulate blue. Expect 3.33 V at {p.cups} for 5 V on yellow. Measure AVcc and set referenceVolts. An open signal can look like calm wind.")
        else:
            warning = ("Both can ship as ID 2", "Commission the cups alone to ID 3 on a separate bench. Only then add the vane.")
            check = ("Check both replies", "WindBridge05 only reads. DigitalWind commissioning on a separate Mega uses different pins. Return to Serial2 for this build. Check the vane revision. Confirm the cups respond when spun.")
        refs = ["Gravity cable", "DFR0845"] if automatic else ["Enable examples", "RS-485 cabling"]
        self.end(warning, [adapter_note, power, check], refs + ["SEN0482", "SEN0170" if analog else "SEN0483"])

    def digital(self):
        self.sensors(False, True)

    def analog(self):
        self.sensors(True, True)

    def manual(self):
        self.sensors(False, False)

    def manual_analog(self):
        self.sensors(True, False)

    def auto_divider(self):
        self.component(923, 344, 233, 174, "SEN0170", "cups", self.pins.cups)
        self.line(BLUE, 3.2, (897, 496), (923, 496))
        self.cross(894, 496, BLUE)
        self.separator(59, 233, 415)
        self.label(231, 445, "GND", 15, BLACK, "right", True)
        self.label(231, 473, self.pins.cups, 15, INK, "right", True)
        self.wire(BLACK, (249, 440), (812, 440))
        self.dot(812, 440, BLACK)
        self.dot(249, 440, BLACK, hollow=True)
        self.wire(VIOLET, (249, 468), (500, 468))
        self.dot(249, 468, VIOLET, hollow=True)
        self.wire(YELLOW, (500, 468), (923, 468))
        self.wire(VIOLET, (353, 468), (353, 502), (459, 502))
        self.dot(353, 468, VIOLET)
        self.wire(BLACK, (541, 502), (622, 502), (622, 440))
        self.dot(622, 440, BLACK)
        for y, name in [(468, "10 kΩ"), (502, "20 kΩ")]:
            self.box(456, y-11, 88, 22, WHITE, INK, 1)
            self.mark(500, y+5, name, INK)
        self.label(725, 434, "Shared 0 V", 13.6, BLACK, "center")
        self.label(750, 491, "Analog voltage", 13.6, MUTED, "center")
        self.sensor_leads(412, [("Red", "+12 V", RED), ("Black", "0 V", BLACK),
                                ("Yellow", "0-5 V", YELLOW), ("Blue", "Insulate", BLUE)])

    def manual_divider(self):
        self.component(922, 342, 234, 174, "SEN0170", "cups", "0-5 V")
        self.sensor_leads(410, [("Red", "+12 V", RED), ("Blue", "Insulate", BLUE),
                                ("Black", "0 V", BLACK), ("Yellow", "0-5 V", YELLOW)])
        self.label(221, 499, self.pins.cups, 15, INK, "right", True)
        self.line(VIOLET, 3.5, (237, 494), (916, 494))
        self.dot(237, 494, VIOLET, hollow=True)
        self.line(BLACK, 3.5, (312, 379), (312, 494))
        self.dot(312, 379, BLACK)
        self.dot(312, 494, VIOLET)
        self.box(300, 414, 24, 45, WHITE, INK, 1)
        self.mark(268, 441, "20 kΩ", INK)
        self.box(443, 479, 97, 30, WHITE, INK, 1)
        self.mark(491, 499, "10 kΩ", INK)
        self.mark(727, 515, "Voltage signal")

    def nmea(self):
        self.start("NMEA 0183  /  two independent circuits",
                   "Serial3 at 4800 8N1    /    Start with RX3 alone. Enable TX3 only for a separate verified receiver.")
        for y, incoming in [(155, True), (346, False)]:
            self.panel(44, y, 271, 173, "WIND 3100" if incoming else "Mega 2560",
                       "SOURCE" if incoming else "OPTIONAL")
            self.panel(426, y, 348, 173, "Isolated 0183 " + ("listener" if incoming else "talker"))
            self.panel(885, y, 271, 173, "Mega 2560" if incoming else "REPEAT 3100",
                       "RECEIVE" if incoming else "INPUT 1")
            self.line("#7299A6", 1.7, (600, y+52), (600, y+163), dashed=True)
            if incoming:
                self.row(315, 426, y+75, "White / OUT", "IN A / +", BLUE, 1)
                self.row(315, 426, y+113, "Black / common", "IN B / -", BLACK)
                self.row(774, 885, y+75, "UART OUT", "D15 / RX3", TEAL, 1)
                self.row(774, 885, y+113, "Logic GND", "GND", BLACK)
                self.row(774, 885, y+150, "Logic VCC", "5V", RED, -1)
                self.mark(180, y+153, "Leave yellow separate.")
            else:
                self.row(315, 426, y+75, "D14 / TX3", "UART IN", TEAL, 1)
                self.row(315, 426, y+113, "GND", "Logic GND", BLACK)
                self.row(315, 426, y+150, "5V", "Logic VCC", RED, 1)
                self.row(774, 885, y+75, "DATA OUT", "White / input 1", BLUE, 1)
                self.row(774, 885, y+113, "ISO COM", "Black / common", BLACK)
                self.mark(1020, y+153, "Use one free input.")
        self.end(("Model-specific colours", "White changes direction between instruments. Confirm each model and port before wiring."), [
            ("Receive first", "Top uses a single-ended source and an isolated compatible 5 V UART listener. Use an isolated splitter if loading is uncertain. Leave D14 open for receive only. Keep field common off logic GND."),
            ("Optional BW_TX3=1", "Bottom requires an isolated 5 V UART talker with single-ended DATA and COM outputs. Never ground a differential B / - output. Never parallel talkers. Keep TX3 off in Demo and Capture."),
            ("Use independent supplies", "Power instruments per their manuals. Use interfaces with isolated power paths and non-inverted logic signals. The sensor RS-485 adapter cannot replace these two interfaces. D16 is for sensors only.")],
            ["WIND p.16", "REPEAT pp.11-12", "0183 interfaces"])

    def bench(self):
        p = self.pins
        self.start("USB bench test and optional service jumper",
                   "Two separate setups    /    Disconnect field wiring and shields first    /    Use a spare Mega only")
        for y in (158, 350):
            self.panel(553, y, 220, 168, "Mega 2560")
            self.panel(927, y, 229, 168, "Host PC")
            self.row(773, 927, y+77, "USB", "Console", TEAL, 2, "115200")
        self.panel(44, 158, 285, 168, "USB to UART", "5 V TTL")
        self.row(329, 553, 235, "TXD / idle high", "D15 / RX3", BLUE, 1, "4800 8N1")
        self.row(329, 553, 275, "GND", "GND", BLACK)
        self.mark(186, 308, "RXD, VCC and DTR open")
        self.mark(663, 308, "Leave D14 open")
        self.mark(1041, 273, "USB port 1 to Mega")
        self.mark(1041, 307, "USB port 2 to UART")
        self.panel(44, 350, 285, 168, "Service strap", "POWER OFF")
        self.row(329, 553, 428, "Strap pin 1", f"{p.service} / {p.serviceAlias}", VIOLET)
        self.row(329, 553, 489, "Strap pin 2", "GND", BLACK)
        self.line(INK, 3, (158, 428), (116, 428), (116, 489), (158, 489))
        for y in (428, 489):
            self.dot(158, y, INK, hollow=True)
        self.mark(1041, 464, "STATUS then SHOW")
        self.mark(1041, 491, "USB only")
        self.end(("Service moved", f"Analog header {p.service} has digital alias {p.serviceAlias}. D15 is RX3. Never use D22 or D15 as the strap."), [
            ("Top · test RX3", "Choose Listener and Sentences. Keep TX3 and CAN off. Feed tools/simulate.py to a separate USB-UART adapter. Monitor the Mega over its own USB port. No RS-232 or RS-485 levels here."),
            ("Bottom · enable first", f"Set BW_SERVICE_PIN=1 and verify {p.service} is free. With power removed, fit the strap and boot on USB. Check STATUS and SHOW with line endings. Avoid writing any unverified EEPROM range."),
            ("Return to normal", f"Power down before removing the strap. Clear BW_SERVICE if forced. Leave {p.service} open on restart. The older v0.4 D22 strap would short an LCD data output. Keep it removed.")])

    def checklist(self):
        p = self.pins
        self.start("Pre-power checklist  /  tick each fitted option",
                   "Spare Mega 2560 only. Remove USB, battery and all module power. Check continuity with the shield in place.")
        rows = [
            ("Display", f"Remove D22 strap. D22-D37 data. RS {p.lcdRS}, WR {p.lcdWR}, CS {p.lcdCS}, RST {p.lcdReset}. Check levels and power."),
            ("Knob", f"{p.encoderA} = A, {p.encoderB} = B, common to GND. No serial device on either line. Button closes {p.pageButton} to GND."),
            ("Motion", "SDA on D20, SCL on D21. Confirm 3.3 V sensor supply, I2C pull-ups, straps and level shift."),
            ("Wind", f"One adapter only. D16 TX2 to DI, D17 RX2 from RO. {p.manualDE} open for automatic, checked for manual."),
            ("Sensors", f"Digital ID 2 + ID 3 verified separately, or vane ID 2 with {p.cups} divider and shared return."),
            ("0183", "Isolated RX to D15. D14 open by default. No talker on D16. Confirm each instrument model."),
            ("Service", f"{p.service} / {p.serviceAlias} open for normal use. USB UART D0/D1 free of shields. No second 5 V supply."),
            ("CAN", f"Disconnected unless touch, SD, SPI, CS on {p.canCS} and reset are verified. No steering connection."),
            ("Power", "Fuses and current budgets checked. No 12 V at logic pins. Power one subsystem at a time."),
        ]
        for i, (key, desc) in enumerate(rows):
            top = 156 + i*40
            self.box(44, top, 1112, 40, CLOUD if not i%2 else WHITE)
            self.box(57, top+11, 18, 18, WHITE, INK, 2)
            self.label(93, top+26, key, 15.3, TEAL, bold=True, limit=112)
            self.label(215, top+26, desc, 15.1, INK, limit=931)
        self.end(("Record the physical build", "Treat these as bench drafts. Keep the original board separate. Stop at any mismatch."), [
            ("Shield model and revision", "______________________________"),
            ("Adapter and switch positions", "______________________________"),
            ("Date and firmware profile", "______________________________")])
        # The writable space under each line is intentional.


def render_guide(pins):
    template = (DOCS / "wiring05.md.in").read_text(encoding="utf-8")
    return Template(template).substitute(vars(pins), serviceAlias=pins.serviceAlias,
                                         manualNumber=pins.manualNumber, code=pins.code)


def render_pdf(path, pins):
    fonts = Path(reportlab.__file__).resolve().parent / "fonts"
    for name, file in [("Vera", "Vera.ttf"), ("VeraBold", "VeraBd.ttf")]:
        pdfmetrics.registerFont(TTFont(name, str(fonts / file)))
    pdf = Canvas(str(path), pagesize=PAGE, invariant=1)
    pdf.setTitle("Arduino Boat | WindBridge05 bench wiring")
    pdf.setAuthor("Arduino Boat")
    for index, name in enumerate(PAGES, 1):
        sheet = Panel(pdf, index, pins)
        getattr(sheet, name.replace("-", "_"))()
    pdf.save()


def render(destination=DOCS):
    pins = Pins.read()
    guide = render_guide(pins)
    poppler = which("pdftoppm")
    if not poppler:
        raise SystemExit("Install Poppler and add pdftoppm to PATH.")
    out = destination / "wiring05"
    out.mkdir(parents=True, exist_ok=True)
    path = out / "windbridge05.pdf"
    render_pdf(path, pins)
    for number, name in enumerate(PAGES, 1):
        run([poppler, "-png", "-f", str(number), "-l", str(number), "-singlefile",
             "-scale-to", "2400", str(path), str(out / name)], check=True)
    (destination / "wiring05.md").write_bytes(guide.encode("utf-8"))
    print(f"Generated {len(PAGES)} wiring sheets and guide for pin map {pins.code}")


if __name__ == "__main__":
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, default=DOCS, help="Destination documentation directory")
    render(parser.parse_args().out)
