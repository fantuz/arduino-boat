# WindBridge04 wiring guide

[Print eight A4 sheets](wiring04/windbridge04.pdf) · [Original two sensor drawings](wiring.pdf) · [Build and service settings](windbridge04.md) · [Search for the earlier sketch](sketch-search.md)

These are **bench examples for a spare 5 V Mega 2560**. The firmware fixes the Mega pins. The sensor colours apply to the specified DFRobot models. Shield jumpers, interface power, NAVMAN model and the hardware and sketch from around 2021 are still unknown. The diagrams assign no terminals to the old box. Keep it separate and follow the [preservation guide](firmware-recovery.md) if found.

![WindBridge04 inputs, outputs and interface boundaries](wiring04/ports.png)

## Choose the drawings

Use one input route and add outputs only after checking the readings on USB. Set the options in [Profile.h](../examples/WindBridge04/Profile.h) and rebuild. These are v0.4 settings. The [earlier bridge](integration.md) uses different option names.

| Sheet | Bench task | Settings or companion sheet |
| --- | --- | --- |
| [01 · Port map](wiring04/ports.png) | Identify the interfaces and signal directions | Start with `BW_SOURCE=Demo` and USB only |
| [02 · Automatic direction](wiring04/automatic.png) | DFR0845 or a shield with a selectable UART | `BW_DE_PIN=-1` with [Digital](digital-wind.png) or [Analog](analog-wind.png) |
| [03 · Manual digital](wiring04/manual.png) | Non-isolated module, vane and digital cups | `BW_SOURCE=Digital` and `BW_DE_PIN=7` |
| [04 · Capture](wiring04/listener.png) | Confirmed WIND 3100 or equivalent verified single-ended feed | `BW_SOURCE=Listener`, `BW_USB=Capture`, `BW_TX2=0`, `BW_CAN=0` |
| [05 · Output](wiring04/talker.png) | Send relative MWV to a free REPEAT 3100 input | `BW_TX2=1`, with Digital, Analog or Listener and USB Sentences or Diagnostics |
| [06 · CAN](wiring04/can.png) | Isolated MCP2515 on a test backbone | [CAN build, identity and reset requirements](gateway-build.md) |
| [07 · Simulator and service](wiring04/bench.png) | Test the parser without NAVMAN or enter service mode | Two separate circuits, detailed below |
| [08 · Manual analog](wiring04/analog.png) | RS-485 vane and SEN0170 voltage divider | `BW_SOURCE=Analog` and `BW_DE_PIN=7` |

Dots join conductors. A gap at a crossing means the wires pass each other. Arrows show data direction. Sheet 01 and the heavy backbone line on 06 show complete interfaces or cables. Connector locations are schematic. Read the pin labels on the hardware before making a cable.

## Pin checklist

| Mega 2560 | Connect to | Electrical check |
| --- | --- | --- |
| USB | Computer, 115200 baud | Keep D0/D1 free of shields. USB can reset the board |
| D18 TX1 → DI, D19 RX1 ← RO | One half-duplex RS-485 adapter, 9600 8N1 | On the named Gravity lead, green T goes to D18 and blue R to D19 |
| D7 | Joined DE and active-low /RE when supported | Manual mode only. LOW receives. Check that the driver stays off during reset |
| A0 | Junction of 10 kΩ from SEN0170 yellow and 20 kΩ to GND | Analog only. Use a shared return and measure the junction before connecting A0 |
| D15 RX3 | Non-inverted UART output of isolated NMEA 0183 listener, 4800 8N1 | Leave D14 TX3 open. Use one source at a time |
| D16 TX2 | UART input of separate isolated 0183 talker, 4800 8N1 | D17 RX2 unused. External output is off by default |
| D50 / D51 / D52 / D53 | MCP2515 SO / SI / SCK / CS | Verify 5 V compatibility, CS idle high, INT disconnected |
| D22 | Local jumper to logic GND at boot | Open for normal use. Ground for USB service on the spare only |

Verify with the [Mega pinout](https://docs.arduino.cc/resources/pinouts/A000067-full-pinout.pdf), [sensor port](../examples/WindBridge04/MegaSensors.h), [sketch startup](../examples/WindBridge04/WindBridge04.ino) and [MCP2515 driver](../examples/WindBridge04/MegaCan.h). A reroutable shield may still occupy other pins. Check D7, D22, SPI and chip selects before stacking.

## Prepare the sensor side

1. Disconnect all supplies, including USB. Photograph jumper positions. Confirm the exact adapter model, logic voltage, isolation, terminal functions and direction method in its schematic. A fixed D0/D1 shield needs rerouting. Active-low transmit or two independent enables require firmware changes. Use the [adapter worksheet](adapters.md#record-a-new-adapter).
2. Use a regulated, current-limited 12 V sensor supply with a fuse near the source sized for the leads and load. Keep 12 V away from all Mega logic. Check the USB current budget before powering modules from 5V. Do not parallel supplies. On the DFR0845 leave both 12 V connections unused with the external sensor supply shown. In Digital mode keep its field return floating from USB ground. Analog intentionally joins them for A0.
3. For manual control, R1 holds the driver off while the Mega pin floats. Check existing bias, enable thresholds and worst-case input current before selecting a pull-down. An existing pull-up, automatic direction or incompatible enable circuit changes the design. Confirm low at reset and release after the final request stop bit. R1 is separate from bus bias and end termination. See the [TI enable example](https://www.ti.com/lit/ds/symlink/sn75176b.pdf) and [RS-485 design guide](https://www.ti.com/lit/an/slla272d/slla272d.pdf).
4. **Digital only**. Commission the SEN0483 alone using [DigitalWind](../README.md#digitalwind--one-rs-485-pair). On a manual module use `ADAPTER = {7, true}` in a local copy of that tool. Verify ID 3 before connecting the ID 2 vane. Both sensors can ship at ID 2. Connect like signals on a single short twisted-pair trunk. Verify A/B polarity against the actual module.
5. **Analog only**. Insulate the SEN0170 blue lead. Use 1% resistors. Yellow at 2.50 V gives about 1.67 V at A0, or 341 counts with a 5.00 V reference. Set `referenceVolts` to measured AVcc. An open circuit can read as calm. Verify with spinning cups. No address change is needed.
6. Select the vane revision and `BW_USB=Diagnostics`. Keep TX2 and CAN off. Verify the four quadrants, speed response, loss of one channel and recovery before attaching a receiver. Check existing bias and termination before extending beyond the bench.

The source pin tables are [SEN0482](https://wiki.dfrobot.com/sen0482/), [SEN0483](https://wiki.dfrobot.com/sen0483/), [SEN0170](https://wiki.dfrobot.com/sen0170/) and the [DFR0845 Gravity cable example](https://wiki.dfrobot.com/sen0658/docs/21685).

## Keep the two NAVMAN routes separate

**Read first.** On a confirmed [WIND 3100, page 16](https://www.instructionsmanuals.com/sites/default/files/2019-06/Navman-WIND_3100-en.pdf#page=16), white is OUT and black is common. Use a single-ended-compatible isolated listener. Do not inject wind into yellow, NavBus or the masthead connector. If a receiver already occupies the feed, check loading or use an isolated buffered splitter. Record with [capture.py](../tools/README.md#record-an-existing-feed) on the spare's USB port. Flag any SIM data. Keep raw logs private.

**Send only to a verified input.** On a [REPEAT 3100, pages 11-12](https://www.instructionsmanuals.com/sites/default/files/2019-06/Navman-REPEAT_3100-en.pdf#page=11), white, yellow and green are inputs 1, 2 and 3. Choose one free input. Sheet 05 requires an isolated talker with a documented single-ended output and isolated common. Never substitute a differential negative output for that common. [Actisense sections 8 and 9](https://actisense.com/wp-content/uploads/2021/01/Everything-you-need-to-know-about-NMEA-0183-1.pdf#page=11) explain the difference. Supply each instrument separately according to its manual. Keep field commons off logic GND.

The listener can regenerate relative MWV to a **separate** receiver. It discards other messages on that output. Capture retains the incoming byte stream and disables both external outputs. Until the old sketch is identified, its expected messages, cadence, timeout, electrical input and baud remain open. A working REPEAT test cannot establish compatibility with that box.

## Prove the CAN path separately

Use the [gateway guide](gateway-build.md) before connecting power. Sheet 06 assumes a logic-powered, galvanically isolated interface with isolated DC/DC and a bus-side CAN reference. Check the exact module. A generic MCP2515 board with a shared-ground transceiver does not provide that barrier.

- Use a disconnected test backbone with one switched, fused 12 V network power tee and a second active CAN node. Maintain shield continuity with a single drain bond at the power tap. On this self-powered drop, isolate the spare NET-S wire. Keep NET-C on the isolated side. Follow the [power instructions](https://www8.garmin.com/manuals/webhelp/GUID-1415AAD0-FE63-42A6-8F8D-DB713D616122/EN-US/GUID-816FDA8B-B36A-4003-BDB6-D161F9020E15.html) and [cable and termination guide](https://actisense.com/news/3-fundamentals-of-designing-an-nmea-2000-network/).
- With all power removed, check for about 60 Ω between H and L from the two 120 Ω end terminators. Disable extra termination at drops. Verify controller reset or transceiver inhibit independently before any live network trial.
- Check address claim, apparent reference, angle, speed and missing wind with an independent decoder. PGN 130306 can repeat the same observation. The sensor poll rate remains 2 Hz.

## Test without the original box

**Sheet 07, upper circuit.** Set `BW_SOURCE=Listener`, `BW_USB=Sentences`, `BW_TX2=0` and `BW_CAN=0`. Disconnect all field interfaces. Use a powered, non-inverted 5 V logic USB-UART adapter as a separate transmitter. Connect only its TXD to D15 and GND to GND. Keep both endpoints powered while driving the line. The adapter's USB port and the Mega console are different ports. Substitute the adapter's actual port below.

```sh
python -m pip install pyserial
python tools/simulate.py --port COM7 --hz 2 --faults
```

Watch the spare's USB monitor at 115200. Expect valid relative MWV, gaps during invalid or expired wind, then recovery. Capture mode instead copies the bad frames too. See the [simulator guide](../tools/README.md).

**Sheet 07, lower circuit.** Disconnect the transmitter and all power before fitting the D22 jumper. Boot on USB, send `STATUS` and `SHOW` with a line ending, then unplug before removing the strap. Use the [EEPROM and watchdog procedure](windbridge04.md) for any further work. Both features are internal to the Mega. Neither needs an external module.

## Regenerate the drawings

From the repository root, run `python docs/render_bridge.py` with ReportLab installed and Poppler's `pdftoppm` on PATH. The [renderer](render_bridge.py) uses the original drawing primitives and writes only the eight PNGs and PDF under `docs/wiring04/`. The original [two sensor sheets](wiring.pdf) remain independent.
