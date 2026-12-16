"""Generate the WindBridge04 A4 wiring supplement. Run python docs/render_bridge.py."""
from pathlib import Path
from shutil import which
from subprocess import run

import reportlab
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.pdfgen.canvas import Canvas

from render_wiring import (BLACK, BLUE, BORDER, CLOUD, GREEN, HEIGHT, INK, MUTED,
                           ORANGE, PAGE, RED, SOURCES, Sheet, TEAL, VIOLET, WHITE, YELLOW)

OUT = Path(__file__).resolve().parent / "wiring04"
MANUAL = "https://www.instructionsmanuals.com/sites/default/files/2019-06/Navman-"
GARMIN = ("https://www8.garmin.com/manuals/webhelp/"
          "GUID-1415AAD0-FE63-42A6-8F8D-DB713D616122/EN-US/")
LINKS = dict(SOURCES, **{
    "WIND p.16": MANUAL + "WIND_3100-en.pdf#page=16",
    "REPEAT pp.11-12": MANUAL + "REPEAT_3100-en.pdf#page=11",
    "0183 interfaces": ("https://actisense.com/wp-content/uploads/2021/01/"
                        "Everything-you-need-to-know-about-NMEA-0183-1.pdf#page=11"),
    "Enable examples": "https://www.ti.com/lit/ds/symlink/sn75176b.pdf",
    "CAN hardware": "https://ttlappalainen.github.io/NMEA2000/page_h_w_set_up.html",
    "Network power": GARMIN + "GUID-816FDA8B-B36A-4003-BDB6-D161F9020E15.html",
    "Termination": "https://actisense.com/news/3-fundamentals-of-designing-an-nmea-2000-network/",
})
PAGES = ("ports", "automatic", "manual", "listener", "talker", "can", "bench", "analog")


class Bridge(Sheet):
    def start(self, title, subtitle):
        number = self.number
        self.pdf.bookmarkPage(PAGES[number - 1])
        self.pdf.addOutlineEntry(title, PAGES[number - 1])
        self.box(44, 29, 24, 6, TEAL)
        self.box(71, 29, 10, 6, YELLOW)
        self.label(94, 37, "ARDUINO BOAT   /   WINDBRIDGE 04", 13, TEAL, bold=True)
        self.label(1156, 37, f"BENCH DRAFT   /   MEGA 2560   /   {number:02}",
                   14, MUTED, "right", True)
        self.label(44, 84, title, 32, bold=True, limit=1112)
        self.label(45, 116, subtitle, 16.8, MUTED, limit=1110)
        self.line(BORDER, 1.3, (44, 137), (1156, 137))

    def end(self, warning, notes, sources=()):
        self.notice(*warning)
        for index, (title, body) in enumerate(notes):
            self.note(index, title, body)
        self.line(BORDER, 1.2, (44, 794), (1156, 794))
        x = 60 + self.label(44, 821, "REFERENCES", 12.2, MUTED, bold=True)
        for name in ("Mega pinout", *sources):
            w = self.label(x, 821, name, 13.1, TEAL)
            self.line("#93BAB7", 0.85, (x, 824), (x + w, 824))
            self.pdf.linkURL(LINKS[name], (x, HEIGHT - 829, x + w, HEIGHT - 803),
                             relative=1, thickness=0)
            x += w + 20
        assert x < 1045
        self.label(1156, 822, f"{self.number:02}  /  {len(PAGES):02}", 14, INK, "right", True)
        self.pdf.restoreState()
        self.pdf.showPage()

    def panel(self, x, y, w, h, title, tag=""):
        self.box(x, y, w, h, CLOUD, BORDER, 6)
        self.box(x + 1, y + 1, w - 2, 44, WHITE, radius=5)
        self.line(BORDER, 1, (x + 1, y + 45), (x + w - 1, y + 45))
        tw = self.label(x + w - 15, y + 28, tag, 12.6, TEAL, "right", True)
        self.label(x + 15, y + 29, title, 17.5, bold=True, limit=w - 36 - tw)

    def row(self, x1, x2, y, left, right, color, direction=0, caption=""):
        self.label(x1 - 16, y + 5, left, 15, INK, "right", True)
        self.label(x2 + 16, y + 5, right, 15, INK, "left", True)
        self.wire(color, (x1, y), (x2, y))
        for x in (x1, x2):
            self.dot(x, y, color, hollow=True)
        if direction in (1, 2):
            self.arrow(x2 - 17, y, color)
        if direction in (-1, 2):
            self.arrow(x1 + 17, y, color, -1)
        if caption:
            self.label((x1 + x2) / 2, y - 8, caption, 12.6, MUTED, "center", limit=x2-x1-5)

    def mark(self, x, y, text, color=MUTED, limit=250):
        self.label(x, y, text, 14.4, color, "center", limit=limit)

    def separator(self, x1, x2, y):
        self.line(BORDER, 1.2, (x1, y), (x2, y))

    def ports(self):
        self.start("How the wind bridge connects",
                   "Choose one wind source. Add each output separately. Lines on this sheet represent interfaces or cables.")
        self.panel(44, 158, 272, 156, "Wind sensors", "02 / 03 / 08")
        self.panel(44, 338, 272, 175, "Existing talker", "04")
        self.panel(455, 158, 290, 355, "Mega 2560", "5 V LOGIC")
        self.panel(882, 158, 274, 103, "USB host", "07")
        self.panel(882, 280, 274, 105, "0183 receiver", "05")
        self.panel(882, 404, 274, 109, "NMEA 2000", "06")
        for y, left, right, color, arrow, caption in [
                (236, "RS-485 adapter", "D18 / D19", TEAL, 2, "Serial1"),
                (283, "SEN0170 divider", "A0", VIOLET, 1, "Analog only"),
                (424, "Isolated listener", "D15", BLUE, 1, "Serial3 RX")]:
            self.row(316, 455, y, left, right, color, arrow, caption)
        for y, left, right, color, arrow, caption in [
                (235, "USB", "Log or configure", BLACK, 2, "115200"),
                (349, "D16", "Isolated talker", BLUE, 1, "Serial2 TX"),
                (478, "D50-D53", "MCP2515 + isolation", TEAL, 2, "SPI")]:
            self.row(745, 882, y, left, right, color, arrow, caption)
        self.separator(472, 728, 309)
        self.label(567, 348, "Apparent wind", 18, TEAL, "center", True)
        self.mark(567, 374, "Quality + age checks")
        self.separator(472, 728, 392)
        self.mark(180, 462, "Listen to one verified output")
        self.mark(180, 488, "or a bench simulator.")
        self.end(("Unknown hardware", "The older box has no assigned pins here. Leave it disconnected and preserve its state."), [
            ("Choose the input", "Digital uses a vane and Modbus cups. Analog uses the same vane and voltage cups. Listener takes relative MWV via RX3. In sensor modes RX3 only monitors the line."),
            ("Bring up one link at a time", "Start with Demo over USB. Confirm each field interface separately before combining them. Remove all power before rewiring. The numbers on the blocks point to detail sheets."),
            ("Keep the buses distinct", "The RS-485 pair, NMEA 0183 leads and CAN pair use separate interfaces. Never connect their wires together. Use only a spare Mega. Leave vessel controls disconnected.")],
            ["DFR0845", "0183 interfaces", "CAN hardware"])

    def automatic(self):
        self.start("Automatic RS-485 adapter or reroutable shield",
                   "BW_DE_PIN=-1    /    Serial1 at 9600 8N1    /    Two alternative host connections to the same sensor bus")
        for y, name, tag, labels in [
                (157, "DFR0845", "ISOLATED", ("T / green", "R / blue", "+ / red", "- / black")),
                (345, "Automatic shield", "EXAMPLE", ("DI / RX in", "RO / TX out", "VCC", "Logic GND"))]:
            self.panel(44, y, 195, 174, "Mega 2560")
            self.panel(370, y, 292, 174, name, tag)
            self.panel(802, y, 354, 174, "Sensor trunk", "RS-485")
            if name == "DFR0845":
                self.line("#7299A6", 1.6, (531, y+54), (531, y+163), dashed=True)
            for i, (pin, label, col, arrow) in enumerate(zip(
                    ("D18 / TX1", "D19 / RX1", "5V", "GND"), labels,
                    (TEAL, BLUE, RED, BLACK), (1, -1, 0, 0))):
                self.row(239, 370, y + 66 + i * 29, pin, label, col, arrow)
            for i, (pin, label, col) in enumerate([
                    ("A / +", "Yellow   A / +", YELLOW), ("B / -", "Green   B / -", GREEN),
                    ("Field 0 V", "Black   0 V", BLACK)]):
                self.row(662, 802, y + 66 + i * 29, pin, label, col, 0)
            self.mark(979, y + 155, "Red to separate fused +12 V", RED, 325)
            self.mark(732, y + 154, "D7 open", MUTED, 115)
        self.end(("Use one adapter", "Both rows are alternatives. The cable colours on the right apply only to SEN0482 and SEN0483."), [
            ("DFR0845", "T and R follow the host labels on this Gravity cable. Leave both 12 V terminals unused. Connect the adapter field GND to the sensor supply return. Use a floating regulated 12 V supply."),
            ("Other shields", "Confirm automatic direction, 5 V compatibility and jumper routing. Disconnect D0/D1 from the shield. A non-isolated shield shares logic GND with field 0 V. Check the board schematic."),
            ("Pick the sensor pair", "Digital uses SEN0482 ID 2 and SEN0483 ID 3. Analog puts only the vane on this trunk. Use the original AnalogWind divider sheet for SEN0170. Its common return bypasses isolation.")],
            ["Gravity cable", "DFR0845", "SEN0482", "SEN0483", "SEN0170"])

    def manual(self):
        self.start("Manual RS-485 direction on D7",
                   "BW_SOURCE=Digital    /    BW_DE_PIN=7    /    Non-isolated 5 V module with active-high DE and active-low /RE")
        self.manual_bus(False)
        self.end(("Shared ground", "Use this only on a short bench circuit. Keep 12 V off the Mega and transceiver. Dots indicate joins."), [
            ("Check R1 first", "Use the board's receive bias if fitted. Otherwise size a pull-down from the joined enables to GND using the input specifications. Verify LOW with the Mega in reset. Tie DE and /RE only if allowed."),
            ("Prepare the bus", "Use a regulated supply. Size F1 for the leads and load. Set the speed sensor to ID 3 with DigitalWind while the vane is unplugged. Set D7 in that sketch too. Power down before joining the pair."),
            ("Verify turnaround", "A shield can use this route if it exposes the same signals. Check A/B polarity by function. D7 rises for the request and falls after the final stop bit. Confirm replies at 9600 8N1.")],
            ["Enable examples", "RS-485 cabling", "SEN0482", "SEN0483"])

    def manual_bus(self, analog):
        self.panel(44, 157, 193, 359, "Mega 2560")
        self.panel(405, 157, 275, 241, "Bare transceiver")
        self.component(922, 155, 234, 174, "SEN0482", "vane", "ID 2")
        for y, pin, name, color, arrow in [
                (223, "D18 / TX1", "DI", TEAL, 1), (251, "D19 / RX1", "RO", BLUE, -1),
                (293, "D7", "DE", VIOLET, 1), (353, "5V", "VCC", RED, 0),
                (379, "GND", "GND", BLACK, 0)]:
            self.row(237, 405, y, pin, name, color, arrow)
        self.wire(VIOLET, (352, 293), (352, 321), (405, 321))
        self.dot(352, 293, VIOLET)
        self.dot(405, 321, VIOLET, hollow=True)
        self.label(421, 326, "/RE", 15, bold=True)
        self.wire(VIOLET, (279, 293), (279, 379))
        self.dot(279, 293, VIOLET)
        self.dot(279, 379, BLACK)
        self.box(266, 309, 26, 36, WHITE, VIOLET, 1)
        self.mark(321, 332, "R1", VIOLET)
        self.mark(140, 433, "R1 holds D7 low")
        self.mark(140, 457, "during reset.")
        if not analog:
            self.mark(140, 487, "LOW = receive", TEAL)
            self.panel(405, 416, 275, 100, "12 V DC supply")
        else:
            self.box(405, 410, 275, 41, CLOUD, BORDER, 4)
            self.mark(535, 436, "DC supply", TEAL)
        # The module GND terminal is also the return for the independent supply.
        rail = 431 if analog else 485
        self.wire(BLACK, (375, 379), (375, rail), (405, rail))
        self.dot(375, 379, BLACK)
        self.dot(405, rail, BLACK, hollow=True)
        self.label(421, rail+5, "0 V", 15, bold=True)
        for y, name in [(223, "A / +"), (251, "B / -"), (279, "GND"), (rail, "+12 V")]:
            self.label(664, y + 5, name, 15, INK, "right", True)
        self.line(BLACK, 2, (471, 379), (579, 379), (579, 279), (608, 279))
        for y, x, color in [(223, 721, YELLOW), (251, 766, GREEN), (279, 812, BLACK)]:
            self.wire(color, (680, y), (922, y))
            self.dot(680, y, color, hollow=True)
            if not analog or color == BLACK:
                end = 466 if analog else y + 187
                self.wire(color, (x, y), (x, end), (922, end))
                self.dot(x, y, color)
        tap = 410 if analog else 494
        self.wire(RED, (680, rail), (865, rail), (865, 307), (922, 307))
        self.line(RED, 3.5, (865, min(rail, tap)), (865, tap), (922, tap))
        self.dot(865, min(rail, tap), RED)
        self.dot(680, rail, RED, hollow=True)
        self.box(715, rail-7, 40, 14, WHITE, RED, 1)
        self.line(RED, 1.5, (715, rail), (755, rail))
        self.mark(735, rail-15, "F1", RED)
        leads = [("Yellow", "A / +", YELLOW), ("Green", "B / -", GREEN),
                 ("Black", "0 V", BLACK), ("Red", "+12 V", RED)]
        self.sensor_leads(223, leads)
        if not analog:
            self.component(922, 342, 234, 174, "SEN0483", "cups", "ID 3")
            self.sensor_leads(410, leads)

    def analog(self):
        self.start("Voltage cups and a manually switched RS-485 vane",
                   "BW_SOURCE=Analog    /    BW_DE_PIN=7    /    Shared return on a short bench circuit    /    5 V transceiver")
        self.manual_bus(True)
        self.component(922, 342, 234, 174, "SEN0170", "cups", "0-5 V")
        self.sensor_leads(410, [("Red", "+12 V", RED), ("Blue", "Insulate", BLUE),
                                ("Black", "0 V", BLACK), ("Yellow", "0-5 V", YELLOW)])
        self.label(221, 499, "A0", 15, INK, "right", True)
        self.line(VIOLET, 3.5, (237, 494), (916, 494))
        self.dot(237, 494, VIOLET, hollow=True)
        self.line(BLACK, 3.5, (312, 379), (312, 494))
        self.dot(312, 379, BLACK)
        self.dot(312, 494, VIOLET)
        self.box(300, 414, 24, 45, WHITE, INK, 1)
        self.mark(268, 441, "20 kΩ", INK)
        self.box(443, 479, 97, 30, WHITE, INK, 1)
        self.mark(491, 499, "10 kΩ", INK)
        self.mark(727, 515, "Voltage signal", MUTED)
        self.end(("Two yellow leads", "SEN0170 goes to the 10 kΩ resistor. SEN0482 goes to A. Do not connect either to 12 V."), [
            ("Manual direction", "Use the D7 circuit on sheet 03. Confirm the module allows joined DE and /RE. Select R1 for receive mode at reset. The vane is the only Modbus device. No address write is needed."),
            ("Shared supply return", "Use a regulated 12 V sensor supply. Size F1 for the leads and load. The two black leads, 0 V return and logic GND share a reference. Insulate the blue lead individually. Power down before changing wiring."),
            ("Check A0 with a meter", "Fit 1% resistors near the Mega. Measure before connecting A0. A 5 V signal gives 3.33 V at the junction. Set referenceVolts to measured AVcc in Profile.h. An open circuit can look like calm wind.")],
            ["SEN0170", "Analog example", "SEN0482", "Enable examples"])

    def instrument(self, incoming):
        self.panel(44, 175, 258, 321, "WIND 3100" if incoming else "Mega 2560",
                   "SOURCE" if incoming else "SERIAL2")
        self.panel(434, 175, 332, 321, "Isolated 0183 " + ("listener" if incoming else "talker"))
        self.panel(898, 175, 258, 321, "Mega 2560" if incoming else "REPEAT 3100",
                   "SERIAL3" if incoming else "INPUT 1")
        self.line("#7299A6", 2, (600, 232), (600, 452), dashed=True)
        for i, name in enumerate(("FIELD", "LOGIC") if incoming else ("LOGIC", "FIELD")):
            self.label(517 + 166*i, 253, name, 13.5, TEAL, "center", True)
        self.mark(600, 478, "Galvanic isolation", TEAL)
        for x in (173, 1027):
            self.separator(x-112, x+112, 397)
        if incoming:
            self.row(302, 434, 291, "White / OUT", "IN A / +", BLUE, 1, "0183")
            self.row(302, 434, 335, "Black / common", "IN B / -", BLACK)
            self.row(766, 898, 291, "UART OUT", "D15 / RX3", TEAL, 1, "4800 8N1")
            self.row(766, 898, 335, "GND", "GND", BLACK)
            self.row(766, 898, 376, "VCC", "5V", RED, -1)
            left = ["Yellow input unused", "Keep NavBus separate.", "Leave the head as found."]
            right = ["D14 / TX3 open", "D16 / TX2 open", "USB to capture host"]
        else:
            self.row(302, 434, 291, "D16 / TX2", "UART IN", TEAL, 1, "4800 8N1")
            self.row(302, 434, 335, "GND", "GND", BLACK)
            self.row(302, 434, 376, "5V", "VCC", RED, 1)
            self.row(766, 898, 291, "DATA OUT", "White / input 1", BLUE, 1, "0183")
            self.row(766, 898, 335, "ISO COM", "Black / common", BLACK)
            left = ["D17 / RX2 open", "Wind from sensors", "or separate RX3 input"]
            right = ["Alternatives if free", "Yellow / input 2", "Green / input 3"]
        for x, lines in [(173, left), (1027, right)]:
            for i, txt in enumerate(lines):
                self.mark(x, 424 + i*26, txt, TEAL if i == 0 else MUTED, 234)

    def listener(self):
        self.start("Capture the output of a WIND 3100",
                   "BW_SOURCE=Listener    /    BW_USB=Capture    /    BW_TX2=0    /    BW_CAN=0    /    Receive only")
        self.instrument(True)
        self.end(("Confirm the model", "White is an output on WIND 3100. Its yellow input has no documented support for MWV wind data."), [
            ("Instrument side", "Use a working, separately powered instrument per its manual. Check the cable identity. Connect black to the isolated listener's negative input only on this single-ended feed. Keep it off logic GND."),
            ("Listener requirements", "Use a listener rated for single-ended sources with 5 V supply and non-inverted UART output. It must provide isolation including its power path. Use a buffered splitter if loading is uncertain."),
            ("Check the stream", "Log USB at 115200. Look for MWV and VPW. Mark simulator data. A failed head may produce no valid wind. Capture preserves bytes. Change to Sentences to check relative MWV parsing.")],
            ["WIND p.16", "0183 interfaces"])

    def talker(self):
        self.start("Send apparent wind to a REPEAT 3100",
                   "BW_TX2=1    /    Digital, Analog or Listener    /    Isolated single-ended output to one confirmed free input")
        self.instrument(False)
        self.end(("Check the output type", "Use a dedicated isolated signal common. Never ground a differential talker's B / - output."), [
            ("Logic and field sides", "Use a 5 V UART-input talker with isolated power and documented single-ended DATA and COM terminals. Follow its manual. Supply the display separately. Do not link its black lead to Mega GND."),
            ("Select one input", "The example uses white. If occupied, choose one other free input. Do not join inputs or parallel talkers. Use NMEA selection on the display. Check MWV speed 200 and direction 230."),
            ("Confirm expiry", "The default is relative MWV at 2 Hz with fresh data. Disconnect the wind source and check how the receiver handles silence. A future Arduino receiver needs its own verified input circuit and timeout.")],
            ["REPEAT pp.11-12", "0183 interfaces"])

    def can(self):
        self.start("NMEA 2000 on an isolated bench backbone",
                   "BW_CAN=1    /    Qualified identity required    /    SPI to MCP2515    /    250 kbit/s    /    Wind PGN 130306")
        self.panel(44, 153, 198, 268, "Mega 2560")
        self.panel(370, 153, 390, 268, "MCP2515 + isolated CAN", "5 V LOGIC")
        self.panel(904, 153, 252, 165, "Network drop")
        self.line("#7299A6", 2, (554, 210), (554, 409), dashed=True)
        for i, (pin, name, col, direction) in enumerate([
                ("D50 / MISO", "SO", BLUE, -1), ("D51 / MOSI", "SI", TEAL, 1),
                ("D52 / SCK", "SCK", VIOLET, 1), ("D53 / SS", "CS", VIOLET, 1),
                ("5V", "Logic VCC", RED, 1), ("GND", "Logic GND", BLACK, 0)]):
            self.row(242, 370, 223+35*i, pin, name, col, direction)
        self.row(760, 904, 223, "CAN-H", "White / H", TEAL, 0)
        self.row(760, 904, 258, "CAN-L", "Blue / L", BLUE, 0)
        self.row(760, 904, 293, "CAN reference", "Black / NET-C", BLACK)
        self.mark(657, 334, "Isolated bus power", TEAL, 194)
        self.mark(657, 363, "INT open", MUTED)
        self.mark(657, 393, "Local 120 Ω off", MUTED)
        self.box(44, 441, 230, 48, CLOUD, BORDER, 5)
        self.mark(159, 471, "Second active node", INK)
        self.box(437, 441, 313, 48, "#FFF2DD", BORDER, 5)
        self.mark(594, 471, "One switched, fused 12 V feed", ORANGE, 295)
        self.label(890, 372, "Drop cable", 14.5, TEAL, "center", True)
        self.mark(890, 396, "Use a proper tee")
        self.line(INK, 5, (109, 513), (1090, 513))
        for x, top in [(201, 489), (594, 489), (1030, 318)]:
            self.line(INK, 4, (x, top), (x, 513))
            self.box(x-10, 505, 20, 16, TEAL, INK, 2)
        self.label(887, 495, "Linear backbone", 14.5, TEAL, "center", True)
        for x in (44, 1078):
            self.box(x, 499, 78, 28, WHITE, INK, 4)
            self.label(x+39, 518, "120 Ω", 14, INK, "center", True)
        self.end(("Power off to measure", "Expect about 60 Ω between H and L. Two end terminators only. No NET-S connection to the Mega."), [
            ("Interface assumed", "Use a module with isolated DC/DC from logic power and a bus reference terminal. Insulate unused red NET-S at this drop. Manage the drain at the power tap. Verify current budget and the 8 or 16 MHz crystal."),
            ("Keep reset safe", "Hold CS high at reset. Verify hardware inhibit or shared reset before connection. This firmware polls the controller. Keep its INT pin open. Check all shield jumpers including the termination resistor."),
            ("Validate on the bench", "Use a dedicated power tee and matched cables. The second node must acknowledge frames. Verify address claim and decode PGN 130306 independently. A 100 ms transmission slot can repeat a 500 ms observation.")],
            ["CAN hardware", "Network power", "Termination"])

    def bench(self):
        self.start("Test RX3 and the service jumper on a spare Mega",
                   "Two separate bench setups    /    USB console at 115200    /    Disconnect every field interface for both tests")
        self.panel(44, 158, 285, 169, "USB to UART", "5 V TTL")
        self.panel(553, 158, 220, 169, "Mega 2560")
        self.panel(927, 158, 229, 169, "Host PC")
        self.row(329, 553, 235, "TXD / non-inverted", "D15 / RX3", BLUE, 1, "4800 8N1")
        self.row(329, 553, 275, "GND", "GND", BLACK)
        self.row(773, 927, 235, "USB", "Console", TEAL, 2, "115200")
        self.mark(186, 308, "RXD, VCC and DTR open")
        self.mark(663, 308, "D14 and D16 open")
        self.mark(1041, 273, "USB port 1 to Mega")
        self.mark(1041, 307, "USB port 2 to UART")
        self.panel(44, 350, 285, 166, "Service strap", "POWER OFF")
        self.panel(553, 350, 220, 166, "Mega 2560")
        self.panel(927, 350, 229, 166, "Host PC")
        self.row(329, 553, 428, "Strap pin 1", "D22", VIOLET)
        self.row(329, 553, 489, "Strap pin 2", "GND", BLACK)
        self.line(INK, 3, (158, 428), (116, 428), (116, 489), (158, 489))
        for y in (428, 489):
            self.dot(158, y, INK, hollow=True)
        self.row(773, 927, 428, "USB", "Console", TEAL, 2, "115200")
        self.mark(1041, 464, "STATUS then SHOW")
        self.mark(1041, 491, "USB only")
        self.end(("Spare board only", "USB can reset an Arduino. Never try these connections on the unidentified older box."), [
            ("Top · test reception", "Use Listener and Sentences. Feed the adapter's own USB port from tools/simulate.py. Read the Mega on a second port. Use a 5 V UART adapter with idle high. No RS-232 or RS-485 signalling here."),
            ("Bottom · service boot", "Disconnect the adapter and all power first. Link D22 to GND. Power the spare over USB. The LED stays on. Use line endings. No EEPROM space is assigned by default. Do not save into an unknown range."),
            ("Return to normal", "Remove USB power before removing the strap. Clear BW_SERVICE if forced. Reboot with D22 open. For a simpler first test, use the default Demo with only the Mega USB cable.")])


def render():
    poppler = which("pdftoppm")
    if not poppler:
        raise SystemExit("Install Poppler and add pdftoppm to PATH.")
    OUT.mkdir(exist_ok=True)
    fonts = Path(reportlab.__file__).resolve().parent / "fonts"
    for name, file in [("Vera", "Vera.ttf"), ("VeraBold", "VeraBd.ttf")]:
        pdfmetrics.registerFont(TTFont(name, str(fonts / file)))
    path = OUT / "windbridge04.pdf"
    pdf = Canvas(str(path), pagesize=PAGE, invariant=1)
    pdf.setTitle("Arduino Boat | WindBridge04 bench wiring")
    pdf.setAuthor("Arduino Boat")
    for index, name in enumerate(PAGES, 1):
        sheet = Bridge(pdf)
        sheet.number = index
        getattr(sheet, name)()
    pdf.save()
    for number, name in enumerate(PAGES, 1):
        run([poppler, "-png", "-f", str(number), "-l", str(number), "-singlefile",
             "-scale-to", "2400", str(path), str(OUT / name)], check=True)


if __name__ == "__main__":
    render()
