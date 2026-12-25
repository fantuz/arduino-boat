# WindBridge05 wiring for the Mega 2560

<!-- Generated from docs/wiring05.md.in and examples/WindBridge05/Pins.h. Edit those files and render again. -->

**Pin map `36002AAC`** · [Print all 12 sheets](wiring05/windbridge05.pdf) · [Latest PDF and diagrams (ZIP)](https://fantuz.github.io/arduino-boat/WindBridge05-wiring.zip) · [Pre-power checklist](wiring05/checklist.png) · [Pin assignments](../examples/WindBridge05/Pins.h) · [Firmware settings](../examples/WindBridge05/Profile.h)

Match the pin map code at the top of every printed sheet to this guide for the sketch you are building. The code identifies the assignments only. It does not identify or verify your shield.

**Before connecting USB, remove the old D22 service jumper, disconnect the old D16 talker and remove the RS-485 adapter from D18/D19.** The v0.5 LCD drives D22 and the wind adapter now uses D16/D17. Keep the original box intact. Work on a spare 5 V Mega 2560 with steering, actuators and vessel networks disconnected.

These assignments come from the v0.5 sketch. Match this guide to the [pin definitions](../examples/WindBridge05/Pins.h) in the build you plan to use. Actual shield routing, voltage conversion, power budget and NAVMAN model still require confirmation on the hardware. The drawings show electrical connections by signal name. Connector positions and wire colours vary by model.

![WindBridge05 overview of display, controls, sensors and separate NMEA interfaces](wiring05/ports.png)

## Move from v0.4 with power off

| Signal | v0.4 | v0.5 action |
| --- | --- | --- |
| Service strap | D22 | **Remove the old strap.** D22 drives LCD DB8. Never ground it. For service, use **A15 / D69** only with `BW_SERVICE_PIN=1`. Leave it open normally |
| Encoder and button | D18 / D19 used by the Serial1 wind adapter | Disconnect both UART leads. Connect encoder **A to D19**, **B to D18** and the page button to **D2** |
| Sensor bus | D16 was optional 0183 TX2. D17 was unused | Use **D16 TX2 → DI**, **D17 RX2 ← RO** on the wind adapter |
| NMEA 0183 receiver | D15 RX3 | Keep the isolated listener here. Never put a jumper on D15 |
| NMEA 0183 transmitter | D14 open | Leave open initially. Optional TX3 uses a separate isolated talker on D14 |
| Manual direction and analog speed | D7 and A0 | Use **D7** for manual direction and **A0** for the divided speed signal when selected. Verify shield clearance |
| Optional CAN controller | D50-D53 | Check D50-D52, hardware SS on D53 and chip select on **D53**. Disconnect CAN until the shield, touch and SD wiring are verified |

Check [Arduino's Mega pinout](https://docs.arduino.cc/resources/pinouts/A000067-full-pinout.pdf) and the [board schematic](https://docs.arduino.cc/resources/schematics/A000067-schematics.pdf). Do not stack shields before checking every occupied pin, including signals brought out to the ICSP header. Firmware options cannot disconnect a hardwired shield trace.

## Assemble the panel one part at a time

Power down before each wiring change, including USB and independently powered modules. Start with `BW_SOURCE=Demo` and `BW_USB=Diagnostics`, no field wiring. Open the Mega USB console at **115200 baud**. Keep D0/D1 free of accessories. Confirm each of sheets 02-04 individually before using `BW_PANEL=1` to enable all three. A full display and backlight can change the supply budget. Verify rails, total current, regulator heating and startup draw. Avoid paralleling power sources or feeding an unpowered module through an I/O pin.

### 02 · Colour LCD

[Display bus diagram](wiring05/lcd.png) · [Panel code](../examples/WindBridge05/Panel.h) · [UTFT Mega pin requirements](https://www.caldirac.com/pic32/Henning_Karlsen/UTFT_Requirements.pdf#page=2)

Use `BW_DISPLAY=1` with the standard 16-bit Mega UTFT mapping, a CTE32HR / ILI9481 panel and a matching shield that supports the Mega's 5 V logic. Verify the actual panel, interface mode, shield orientation, power, backlight driver and level conversion. Never drive raw 3.3 V display inputs from 5 V GPIO. An Uno-style or differently routed TFT shield needs separate verification. These are signal names, **not connector positions**.

| Display bus | Mega pins in matching order |
| --- | --- |
| DB0, DB1, DB2, DB3, DB4, DB5, DB6, DB7 | D37, D36, D35, D34, D33, D32, D31, D30 |
| DB8, DB9, DB10, DB11, DB12, DB13, DB14, DB15 | D22, D23, D24, D25, D26, D27, D28, D29 |
| RS (D/C), WR, CS, LCD RST | D38, D39, D40, D41 |

The low byte runs in descending pin order. The LCD reset signal on D41 is distinct from the Mega RESET terminal. Confirm a legible demo screen before adding field peripherals.

### 03 · Rotary encoder and button

[Encoder and switch diagram](wiring05/controls.png)

Set `BW_CONTROLS=1`. Identify the contacts on an unpowered passive mechanical encoder with a continuity meter. Connect A to D19, B to D18 and common to logic GND. Connect a normally open momentary button between D2 and GND. A separate encoder push switch can serve as the button. The Mega uses pull-ups. This drawing assumes dry contacts. Check the schematic of any powered encoder module first.

Press once per page and turn slowly in both directions. The knob adjusts the displayed reference. The button cycles wind, navigation, motion and diagnostics. No steering device belongs on this circuit.

### 04 · Motion sensor

[LSM9DS1 diagram](wiring05/motion.png) · [Motion driver](../examples/WindBridge05/MegaMotion.h) · [ST datasheet](https://www.st.com/resource/en/datasheet/lsm9ds1.pdf#page=28) · [I2C translator principle](https://www.ti.com/lit/ds/symlink/pca9306.pdf)

Set `BW_MOTION=1`. The drawing assumes a **3.3 V breakout** and a complete bidirectional I2C level translator. Confirm the actual breakout's regulator, pull-ups, chip selects, address straps and existing level conversion. Keep 5 V off the low-voltage side.

| Mega / high side | Through the translator | Low side / breakout |
| --- | --- | --- |
| D20 SDA | HV1 ↔ LV1 | SDA |
| D21 SCL | HV2 ↔ LV2 | SCL |
| 5 V | HV supply only | Separate regulated 3.3 V to LV and sensor VCC |
| Logic GND | Common translator GND | Sensor GND and 3.3 V supply return |

Ensure both bus sides have suitable pull-ups to their own rails. Use the translator module's specified enable circuit. The translator does not supply the 3.3 V rail. For I2C the sensor's two chip selects must be high on the sensor side. Default 7-bit device addresses are `BW_IMU_AG=0x6B` and `BW_IMU_M=0x1E`. Alternative straps can select `0x6A` and `0x1C` respectively. Verify before changing either setting. Check axis signs and mounting orientation. Treat magnetic heading as uncalibrated bench information and keep magnets, speakers and high-current cables away.

## 05-08 · Choose one wind circuit

Use **one adapter on Serial2** at 9600 baud, 8N1. The [v0.5 sensor driver](../examples/WindBridge05/MegaSensors.h) uses D16/D17. The two cups options are alternatives. A dot joins conductors. A gap at a crossing shows separation.

| Adapter option | Digital cups + vane | Analog cups + vane |
| --- | --- | --- |
| Automatic `BW_DE_PIN=-1` | [05 · SEN0483 + SEN0482](wiring05/digital.png) | [06 · SEN0170 + SEN0482](wiring05/analog.png) |
| Manual `BW_DE_PIN=7` | [07 · SEN0483 + SEN0482](wiring05/manual.png) | [08 · SEN0170 + SEN0482](wiring05/manual-analog.png) |

**Automatic.** On the [DFR0845](https://wiki.dfrobot.com/dfr0845/), connect green T to D16, blue R to D17, red + to 5 V and black − to logic GND. The [Gravity example](https://wiki.dfrobot.com/sen0658/docs/21685) illustrates the cable labels on a different UART. This sketch uses Serial2. Leave the adapter's 12 V outputs and input unused. Connect its field GND to the sensor supply return. Keep the floating supply return separate from logic GND for Digital. Analog adds a common return for A0 and bypasses the adapter isolation. Another automatic shield must expose the correct UART routes, logic voltage and ground arrangement. Never leave it fixed to Serial or Serial1.

**Manual.** Sheets 07 and 08 assume a short bench circuit with a non-isolated, 5 V compatible transceiver, DI from D16, RO to D17 and shared ground. Join active-high DE and active-low /RE to D7 only if allowed. Select R1 for a LOW reset state using the board's existing bias and input specifications. Verify LOW in reset, HIGH during requests and LOW after the final stop bit. See the [enable logic example](https://www.ti.com/lit/ds/symlink/sn75176b.pdf) and [RS-485 cabling guide](https://www.ti.com/lit/an/slla272d/slla272d.pdf). Avoid adding duplicate termination. The sensor pair is separate from NMEA.

**Sensor power and signals.** Use a regulated, current-limited 12 V bench supply and a fuse close to the source sized for cable and load. Red to fused +12 V, black to sensor 0 V. Keep 12 V off all logic. Check the exact leads against [SEN0482](https://wiki.dfrobot.com/sen0482/), [SEN0483](https://wiki.dfrobot.com/sen0483/) or [SEN0170](https://wiki.dfrobot.com/sen0170/).

- `BW_SOURCE=Digital` uses yellow A/+ and green B/− on the two digital sensors. Both can ship at ID 2. Use the [DigitalWind commissioning procedure](../README.md#digitalwind--one-rs-485-pair) with only the cups attached on a separate bare test setup. **That utility uses D18/D19 on a Mega. Disconnect the panel and all other accessories for that separate setup.** If using a manual adapter, choose a free direction pin on the commissioning board and [set that pin in DigitalWind](adapters.md) to match its wiring. Verify ID 3 for the cups before adding the vane at ID 2. Power off, return the adapter to D16/D17 and reconnect manual direction to D7 if fitted. Load WindBridge05 before connecting the panel.
- `BW_SOURCE=Analog` uses a vane alone at ID 2. The **vane yellow** goes to A/+. The **cups yellow** goes through 10 kΩ to the A0 junction, then 20 kΩ from the junction to GND. Use 1% resistors near the Mega and insulate blue. Join sensor 0 V to logic GND. With A0 disconnected, 5.00 V on yellow should give about 3.33 V at the junction. Measure AVcc for `referenceVolts`. An open signal can look like calm. Verify with spinning cups.

Choose the actual vane revision in `sensorConfig()`. Check the four quadrants, loss and recovery of each channel and the bow correction before using an output.

## 09 · NMEA 0183, input first

[Two isolated circuits](wiring05/nmea.png) · [Actisense connection guide, sections 8-9](https://actisense.com/wp-content/uploads/2021/01/Everything-you-need-to-know-about-NMEA-0183-1.pdf#page=11)

**Receive.** Feed only one verified talker to a compatible isolated 0183 listener. Use non-inverted 5 V logic, UART OUT to D15 RX3 and logic GND to Mega GND, 4800 baud 8N1. D14 stays open by default. On a confirmed [WIND 3100, p.16](https://www.instructionsmanuals.com/sites/default/files/2019-06/Navman-WIND_3100-en.pdf#page=16), white OUT goes to the single-ended-compatible listener's IN A/+ and black common to IN B/−. Keep black off logic GND. Do not inject MWV into yellow, NavBus or the masthead connector. If another device already listens, verify loading or use an isolated buffered splitter.

Use `BW_SOURCE=Listener` and `BW_USB=Capture` for passive byte capture with both transmit options disabled. Capture files can contain positions. Keep them private. For normal reception choose Diagnostics or Sentences. When wind comes from the sensors, RX3 can still bring in navigation data. A wind-only talker may have no position or depth to send. A multichannel feed needs a suitable multiplexer.

**Optional send.** `BW_TX3=1` enables D14 TX3 to the **logic input** of a separate isolated talker. Use a verified receiver and no return loop. On a confirmed [REPEAT 3100, pp.11-12](https://www.instructionsmanuals.com/sites/default/files/2019-06/Navman-REPEAT_3100-en.pdf#page=11) use a compatible single-ended DATA output to one free input, white 1, yellow 2 or green 3. Route the talker's isolated COM to black. Never ground a differential B/− output. Never parallel talkers. Power instruments per their manuals. Check how the receiver expires stale data. Keep Demo and Capture free of external transmitters.

## 10 · Optional NMEA 2000 test network

[CAN diagram](wiring05/can.png) · [Power rules](https://www8.garmin.com/manuals/webhelp/GUID-1415AAD0-FE63-42A6-8F8D-DB713D616122/EN-US/GUID-816FDA8B-B36A-4003-BDB6-D161F9020E15.html) · [Cable and termination guide](https://actisense.com/news/3-fundamentals-of-designing-an-nmea-2000-network/)

Leave CAN disconnected until you verify that the display assembly leaves D50-D53 and the configured CAN chip select free. D53 remains the Mega's hardware SS even if you move the CAN chip select. Check touch, SD and CS with the shield schematic and an unpowered continuity test. A removed SD card alone does not clear the wiring. Only then consider `BW_SPI_CLEAR=1` and `BW_CAN=1` with a verified device identity, matching crystal and [gateway driver](../examples/WindBridge05/MegaCan.h).

Use the isolated, logic-powered interface shown on sheet 10. Connect D50 to SO, D51 to SI, D52 to SCK and D53 to CS. Leave INT open. Check hardware inhibit or shared reset and CS idle high. On the isolated side connect H, L and CAN reference to NET-H, NET-L and NET-C. Keep unused NET-S insulated at this drop. Use one switched fused network power tee, two end terminators, no termination on the drop and a second active node. Verify about 60 Ω between H and L with all power removed. Check address claim and decode PGN 130306 on the separate test network.

## 11-12 · Bench and service

[USB simulator and jumper](wiring05/bench.png) · [Mixed GPS, depth and wind test](windbridge05.md#mixed-input-test) · [Print checklist](wiring05/checklist.png)

- To test without a NAVMAN instrument use the [simulator](../tools/README.md) on a **second** USB port with a non-inverted 5 V logic UART adapter. Disconnect the field listener first. Use TXD to D15 and GND to GND only. Keep VCC, DTR and RXD disconnected and both endpoints powered when driving. Select Listener and Sentences. Watch the Mega's own USB port at 115200. Check bad checksums, source loss and recovery.
- Prefer `BW_SERVICE=1` for USB service without a physical strap. For the optional hardware selector first confirm A15 is free and build with `BW_SERVICE_PIN=1`. Disconnect all power and field hardware, bridge **A15 (D69)** to GND and boot over USB. Check `STATUS` and `SHOW` with line endings. Reserve and back up the EEPROM range before any save. Power off and remove the bridge before normal use. Clear forced service in the normal build. **Never connect this jumper to D15 or D22.**

## Updating the wiring

To change any of the eleven assignments, edit [Pins.h](../examples/WindBridge05/Pins.h), keeping one decimal value per line. Use the Mega digital alias 54 through 69 for A0 through A15. For example, D63 selects analog input A9. The manual adapter option can use `BW_DE_PIN=Pins05::manualDE`. The default `-1` keeps automatic direction. Board-level routing for the UARTs, I2C, SPI and UTFT data bus is fixed for this build. Changing a shield trace or moving a hardware bus requires a separate driver and wiring review.

On a push to `feature/windbridge-v0.5`, the [publishing workflow](../.github/workflows/windbridge05-pages.yml) validates the pin map and renders the guide, PDF and twelve PNGs. It tests a second pin layout in isolation before publishing. If a check fails, the previous downloads remain available. Verify the successful run for your source commit before using the diagrams. Previous versions of the sketch may use different assignments.

For a local build, install Python 3 with the [wiring dependencies](wiring05-requirements.txt) and Poppler's `pdftoppm`. From the repository root run the following commands. Edit [the guide template](wiring05.md.in) and [drawing code](render_bridge05.py) for wording or layout changes. Generated files are replaced during publication.

~~~sh
python -m pip install -r docs/wiring05-requirements.txt
python docs/render_bridge05.py
python tests/v05/wiring_test.py
~~~
