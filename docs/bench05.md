# WindBridge05 bench acceptance record

Use this record after the original box has been photographed and backed up. It can be prepared now and completed later with a spare Mega 2560 and isolated interfaces. Keep vessel power, steering equipment and the installed NMEA network disconnected throughout the bench work.

[Firmware guide](windbridge05.md) · [wiring guide](wiring05.md) · [printable sheets](wiring05/windbridge05.pdf) · [pre-power checklist](wiring05/checklist.png) · [recovery procedure](firmware-recovery.md)

## Record the tested build

Do not accept results without enough information to reproduce the exact image and wiring.

| Field | Recorded value |
| --- | --- |
| Date and operator | PENDING |
| Source commit and GitHub Actions run URL | PENDING |
| Offline ZIP SHA-256 | PENDING |
| Sketch HEX and BIN SHA-256 | PENDING |
| Listener HEX and BIN SHA-256 | PENDING |
| Compile profile and complete `BW_*` flags | PENDING |
| Pin-map code printed on the wiring sheets | PENDING |
| Recovery backup folders and operation logs | PENDING |

## Record the exact hardware and fixtures

Enter `UNKNOWN` until a label, schematic or measurement confirms a field. A product family name is insufficient when shields and adapters have several revisions.

| Item | Model and revision | Supply | Logic level | Isolation | Termination or bias | Evidence |
| --- | --- | --- | --- | --- | --- | --- |
| Mega 2560 | UNKNOWN | USB during bench | 5 V expected | n/a | n/a | Front and rear photographs |
| TFT and shield | UNKNOWN | UNKNOWN | UNKNOWN | n/a | Pin occupancy UNKNOWN | Photographs and shield schematic |
| Rotary encoder and button | UNKNOWN | Mega logic only | UNKNOWN | n/a | Pull-ups UNKNOWN | Pin-by-pin continuity record |
| IMU breakout | UNKNOWN | 3.3 V expected | 3.3 V expected | n/a | I2C pull-ups UNKNOWN | Board markings and schematic |
| Bidirectional I2C translator | UNKNOWN | 5 V and 3.3 V rails | Both sides UNKNOWN | UNKNOWN | Pull-ups UNKNOWN | Both sides and channel labels |
| Regulated 3.3 V source | UNKNOWN | Bench input UNKNOWN | 3.3 V output | n/a | Current limit UNKNOWN | Measured no-load and loaded output |
| RS-485 adapter | UNKNOWN | UNKNOWN | UNKNOWN | UNKNOWN | UNKNOWN | Both sides and terminal labels |
| NMEA 0183 receiver | UNKNOWN | UNKNOWN | UNKNOWN | UNKNOWN | Input type UNKNOWN | Datasheet and terminal labels |
| NMEA 0183 talker | UNKNOWN | UNKNOWN | UNKNOWN | UNKNOWN | Output type UNKNOWN | Datasheet and terminal labels |
| Independent NMEA fixtures | UNKNOWN | Isolated bench supplies | RX and TX known-good | Required | n/a | Replay/capture software and settings |
| CAN shield | UNKNOWN | UNKNOWN | UNKNOWN | UNKNOWN | Crystal and 120 ohm link UNKNOWN | Photographs and schematic |
| Protected 12 V sensor supply | UNKNOWN | Current-limited input | 12 V field output | UNKNOWN | Fuse rating UNKNOWN | Supply setting, fuse and measured polarity |
| SEN0482 vane | Confirm exact variant | Per product label | Field interface | Adapter dependent | Per wiring sheet | Label and cable colours |
| Speed sensor | SEN0483 or SEN0170 | Per product label | RS-485 or analog | Adapter dependent | Per wiring sheet | Label and cable colours |
| SEN0170 divider fixture | 10 kΩ / 20 kΩ, 1% planned | Protected 0–5 V only | A0 at no more than 5 V | Shared return | n/a | Measured resistor values and schematic |

Record the TFT touch, SD, backlight and ICSP connections even when the sketch does not use them. Confirm every occupied pin against [Pins.h](../examples/WindBridge05/Pins.h). The generated pin-map code printed on all wiring sheets must match the code shown by the build you intend to upload.

## Checks available before hardware

| Check | Automated evidence | Current expectation |
| --- | --- | --- |
| Shared NMEA and acquisition logic | GitHub Actions shared suite | Checksums, malformed input, expiry, timer rollover and output slots pass |
| Circular wind and plausibility logic | Inherited safety suite | North crossing, variable wind, calm hysteresis and frozen-channel warnings pass |
| EEPROM and watchdog logic | Inherited safety suite | Every simulated interrupted save preserves a usable slot and reset tokens fail closed |
| v0.5 integration | Virtual Mega profiles | Display, controls, motion, sensors, listener, capture and service profiles pass |
| Host memory safety | Address and undefined-behavior sanitizers | No invalid memory access or undefined behavior |
| AVR release build | Offline Mega toolchain | All profiles compile within the recorded flash and static SRAM ceilings |
| Portable kit | Windows GitHub runner | Both profiles build and verify without network or USB access |
| Wiring outputs | Generated guide test | Twelve diagrams, PDF links, pin-map code and alternate layouts agree |

These checks establish software consistency. They do not measure electrical polarity, isolation, bus loading, processor timing, stack high-water, power integrity or receiver acceptance.

## Staged physical acceptance

Complete one row at a time. Power down before changing a connection. Save the firmware build, operation log, diagnostic capture, photographs and instrument trace named in the evidence column.

| Stage | Connections and exact build | Test | Pass criteria | Result and evidence |
| --- | --- | --- | --- | --- |
| 1 USB recovery | Bare identified Mega on USB power | Run backup twice; compare `flash.bin` and `eeprom.bin` SHA-256 values and verify both manifests. Rehearse `Upload.cmd test` | Both captures are stable and verified. Folder logs may differ. No physical upload occurs during rehearsal | PENDING |
| 2 USB demo | Bare Mega with unmodified defaults: `BW_SOURCE=Demo`, `BW_USB=Diagnostics` | Observe diagnostics and USB enumeration for ten minutes | No field UART is enabled; diagnostics remain sequential; no observed restart, reconnect or queue drop | PENDING |
| 3 display | TFT only: `BW_SOURCE=Demo`, `BW_DISPLAY=1`, `BW_CONTROLS=0`, `BW_MOTION=0` | Inspect the wind page and reboot repeatedly | Stable 480 by 320 image, correct orientation and no startup hang | PENDING |
| 4 controls | TFT, encoder and button: `BW_SOURCE=Demo`, `BW_DISPLAY=1`, `BW_CONTROLS=1`, `BW_MOTION=0` | Rotate both ways, reverse mid-step and press with bounce while visiting every page | One logical step per detent, all four pages reachable and no transmission changes | PENDING |
| 5 motion | Accepted display and controls plus IMU: `BW_SOURCE=Demo`, `BW_PANEL=1` | Hold known level and tilted positions, then disconnect and reconnect I2C | Plausible axes, explicit invalid state and automatic recovery after reconnection | PENDING |
| 6 NMEA input | Accepted panel and isolated receiver on D15: `BW_SOURCE=Listener`, `BW_PANEL=1`, `BW_USB=Diagnostics` | Replay the mixed input and remove RMC, depth and wind independently | Valid fields update, each missing field expires independently and malformed lines are counted | PENDING |
| 7 digital wind | First use `DigitalWind` on a separate bare Mega/D18/D19 fixture for each sensor and address commissioning. Then reconnect the pair to D16/D17 with `BW_SOURCE=Digital`, `BW_PANEL=1`, `BW_DE_PIN=-1` | Poll cups and vane separately during commissioning, then together in WindBridge05. Test missing replies by unplugging only with power off. Test corrupt replies only with the sensors disconnected and an isolated protocol simulator/replay fixture | Verified vane ID/revision and cups ID 3, correct units, no false zero wind and recovery without a burst | PENDING |
| 8 analog wind | Verified divider and vane circuit: `BW_SOURCE=Analog`, `BW_PANEL=1`, `BW_DE_PIN=-1` | Apply measured 0–5 V fixture values and fixed angles. Test open and GND/5 V faults only through the protected divider fixture; never apply 12 V to A0 | Calibrated speed, correct direction and documented open/short behavior without exceeding A0 limits | PENDING |
| 9 EEPROM configuration | All field interfaces disconnected: `BW_SERVICE=1` plus a documented, unused 64-byte `BW_EEPROM_BASE` | Back up first. Use `SHOW`; issue `SET 0 0 0 1000`, `SAVE`, wait for `VERIFIED`, reboot and verify. Repeat with periods 500 and 250. Save before/after EEPROM hashes | The committed record remains readable across resets, the generation advances, and the exact values reload. Restore the accepted settings or backup before continuing | PENDING |
| 10 NMEA output | Separate isolated receiver on D15 and talker on D14: `BW_SOURCE=Listener`, `BW_PANEL=1`, `BW_TX3=1`, `BW_USB=Diagnostics` and the same accepted `BW_EEPROM_BASE` | Test the saved 1000, 500 and 250 ms settings from stage 9, with a backup before each EEPROM change. Test stale input | Correct CR/LF and checksum at 1, 2 and 4 Hz, no catch-up burst, and far-end expiry works | PENDING |
| 11 CAN | Verified shield and isolated test network: `BW_SOURCE=Listener`, `BW_PANEL=1`, `BW_TX3=1`, `BW_USB=Diagnostics`, the same accepted `BW_EEPROM_BASE`, `BW_SPI_CLEAR=1`, `BW_CAN=1`, and verified `BW_CAN_MHZ`, `BW_CAN_UNIQUE`, `BW_CAN_MFG`, `BW_CAN_PRODUCT` | Record crystal and identity. With power off, configure exactly two end terminators and measure about 60 Ω H-to-L; remove a shield terminator if it would make a third. Check address claim, PGN 130306, unavailable wind and bus loss | Correct source identity and wind reference; clean recovery after bus interruption; recorded termination matches the test topology | PENDING |
| 12 watchdog | Spare Mega on USB with every field interface physically disconnected: `BW_SOURCE=Demo`, `BW_USB=Diagnostics`, `BW_WATCHDOG=1`, one separately verified `BW_RESET_HANDOFF`, and `BW_TEST_WATCHDOG_STALL=1` | Record USB from cold power-on. The guarded test build stalls its main loop after 500 ms; never install this build in the boat | Observe `WATCHDOG_PROBE retry=0`, then `retry=1`, then the passive banner. The first reset permits one armed retry; the second stall/reset enters USB-only passive recovery without a reset loop. Preserve the trace, then restore the verified backup or upload the accepted non-probe build using the normal backed-up procedure | PENDING |
| 13 combined soak | Final intended bench assembly and its recorded complete flags | Run 24 hours with synthetic navigation and sensor fixtures while a host records USB continuity and supply | Continuous diagnostics, no observed restart or USB re-enumeration, watchdog retry remains clear, no missed slots or queue drops, and ratings are respected | PENDING |

If the RS-485 adapter needs manual direction, replace `BW_DE_PIN=-1` in stages 7 or 8 with the verified D7 setting from the matching wiring sheet. Do not treat the automatic and manual adapters as interchangeable.

## Measurements to capture

- Record the 5 V, 3.3 V and sensor supply rails at idle, during TFT updates and during sensor and CAN traffic.
- Measure the RS-485 request end, driver release and first sensor response with a logic analyzer.
- Capture D14 at the far end of the isolated NMEA 0183 interface. Record byte timing, polarity, checksum and sentence interval.
- Record maximum `loopUs` and `lateMs`, plus final `missed`, `txDrop`, `usbDrop`, `canDrop`, `good`, `faults`, `reason`, `warn`, `wdt` and `retry` values. These are emitted by the v0.5 diagnostics; do not invent unavailable timing fields.
- Check stack and free memory with an instrumented spare build before enabling the largest panel and CAN profile on the candidate board. The automated static-SRAM limit does not measure stack or dynamic CAN use.
- Photograph every jumper, fuse, termination link and terminal after the accepted configuration is complete.

## Stop conditions

Stop and preserve the evidence if the board identity, voltage, polarity, isolation boundary or pin occupancy differs from the drawings. Stop on an unexplained restart, hot component, supply collapse, unexpected bus transmission, an unconfirmed recovery result, an EEPROM change outside a documented save, or a mismatch between nominally identical firmware/EEPROM captures. Do not resolve an uncertainty by connecting the original boat wiring.
