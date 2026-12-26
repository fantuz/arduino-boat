# WindBridge05 · Mega colour wind and navigation panel

[Preview all four pages on a PC](lcd05.md) with the virtual encoder, local log replay and optional receive-only serial input.

[Sketch](../examples/WindBridge05/WindBridge05.ino) · [Configuration](../examples/WindBridge05/Profile.h) · [Wire by signal](wiring05.md) · [Print 12 sheets](wiring05/windbridge05.pdf) · [Check before power](wiring05/checklist.png) · [Bench acceptance record](bench05.md)

Use a spare Mega 2560. Leave the existing box intact. Before connecting USB, **remove the D22 jumper**, disconnect the old talker from D16 and remove the old RS-485 leads from D18/D19. The v0.5 TFT drives D22. Keeping the old jumper can short a display output to ground. Review the [migration table](wiring05.md#move-from-v04-with-power-off) with all supplies off.

## What the display does

| Page | Readings |
| --- | --- |
| 1 · Apparent wind | Live quality, advisory flags, bow-relative angle, speed in knots and m/s, GPS speed and track, depth below the transducer |
| 2 · Navigation | UTC, SOG, true COG, difference from a local reference, optional waypoint bearing, distance and VMG |
| 3 · Motion | Roll, pitch, uncalibrated magnetic heading, Z gyro rate, GPS altitude, satellites and IMU faults |
| 4 · Diagnostics | Wind sequence, acquisition counts, longest loop gap, missed MWV deadlines, dropped output and IMU faults |

Press the [page button](wiring05.md#03--rotary-encoder-and-button) to change page. The knob changes a local true-track reference by one degree per decoded step, wrapping at 360°. The last line shows the selection. Page 2 shows reference minus COG using the shorter angle. Reset clears the reference. No button or encoder operation writes calibration, changes transmitted wind, or controls steering. Test with actuators disconnected.

`--` means no current reading. Wind expires at 1500 ms or on a failed sensor cycle. Navigation readings expire independently after three seconds. The default display profile refreshes changed text in groups of at most four glyphs per loop after startup. The TFT is never cleared in the running loop. During service, recovery or byte capture the panel is left untouched. A separately powered screen may still show an old image. Verify the mode on USB.

## Rebuild and test in stages

Install this branch as one BoatWind library. Open **File → Examples → BoatWind → WindBridge05**. Use Arduino AVR Boards for the Mega 2560. The source retains the BoatWind release metadata so earlier builds can use the same library. For the display, use **UTFT 2.83** with `CTE32HR`, `ILI9481` enabled and the standard Mega 16-bit data bus. Keep the Uno shield mapping disabled. The UTFT library must provide `BigFont`. No additional encoder, GPS or IMU library is needed. The basic demo requires no UTFT or CAN library.

1. With nothing attached, compile the defaults. `BW_SOURCE=Demo` sends USB diagnostics at 115200 baud. The synthetic wind crosses the bow, goes calm and pauses. No field UARTs, display, I2C, encoder, watchdog, EEPROM writes or CAN are enabled.
2. Verify the screen model, shield, level conversion, supply capacity and pin occupancy. Test `BW_DISPLAY=1` in Demo. Confirm a legible 480 by 320 landscape wind page before installing controls. Test `BW_CONTROLS=1` and `BW_MOTION=1` separately using the [control and motion checks](motion05.md). `BW_PANEL=1` selects all three. Individual switches override that shortcut.
3. For an instrument-free test, use `BW_PANEL=1`, `BW_SOURCE=Listener` and the [mixed simulator](#mixed-input-test). D15 receives the synthetic feed. Verify wind, speed, depth, page changes and missing data. RX3 and optional TX3 share 4800 8N1. Use separate RX and TX interfaces.
4. Remove the simulator before adding another source. For installed sensors choose `Digital` for the SEN0483 or `Analog` for the SEN0170. Both use the SEN0482. Read [sheets 05 through 08](wiring05.md#05-08--choose-one-wind-circuit) before powering the circuit. `BW_DE_PIN=-1` selects automatic direction. Use the manual setting shown in the wiring guide only for a verified active-high circuit. Select vane V1 or V2 and measure AVcc in `sensorConfig()`.
5. Test sensor responses, the bow offset and missing data. WindBridge05 only reads the sensors. **Commission digital cups separately** using the original DigitalWind tool on a bare setup with its own pins. Reconnect to Serial2 for this sketch. Leave external outputs off until a second independent receiver is ready.

Example compile commands from the repository root follow. These commands never upload.

```sh
arduino-cli compile --library . -b arduino:avr:mega examples/WindBridge05
arduino-cli compile --library . -b arduino:avr:mega --build-property "compiler.cpp.extra_flags=-DBW_PANEL=1 -DBW_SOURCE=Listener" examples/WindBridge05
arduino-cli compile --library . -b arduino:avr:mega --build-property "compiler.cpp.extra_flags=-DBW_PANEL=1 -DBW_SOURCE=Digital -DBW_DE_PIN=-1" examples/WindBridge05
```

If the IDE finds multiple UTFT copies, specify the intended directory with `--library /path/to/UTFT` in addition to `--library .`. A successful build cannot identify a physical shield. In particular, verify the touch, backlight and SD signals even if no code uses them.

## Mixed input test

[panel05.py](../tools/panel05.py) generates a repeating 30-second sequence of artificial RMC, GGA, depth and apparent wind. The first command prints the bytes to stdout. For a physical bench test only, install pyserial and substitute the separate transmitter port in the last command. Use [sheet 11](wiring05/bench.png). Leave the Mega USB console on its own port. Keep the vessel network disconnected.

```sh
python tools/panel05.py
python -m pip install pyserial
python tools/panel05.py --port COM7 --seconds 60
```

- Initially expect SOG 10.0 kn, COG 90°, 3.7 m below the transducer and wind 7.2 kn moving clockwise through 0°.
- From 6 to 12 seconds depth is absent. It must expire while GPS and wind keep updating.
- From 13 to 17 seconds wind is absent. The angle and speed must clear.
- At 19 seconds RMC reports invalid, then resumes at 25 seconds. Altitude and satellites can remain available from GGA.
- Stop transmission and confirm all remote readings expire. With Digital or Analog selected, the real sensor pair alone supplies wind, even if a second MWV appears on RX3.

## Interfaces and operation

- **Serial2** polls wind sensors at 9600 8N1 every 500 ms. D16 TX2 and D17 RX2 are dedicated to this bus. Software waits for the last stop bit before releasing manual DE. While the request is shifting out, the loop polls completion and defers display and parsing work. Verify turnaround on the actual adapter.
- **Serial3** receives checksummed 0183 at 4800 8N1 on D15. Sensor modes process RMC, GGA, DPT and DBT alongside wind. Listener uses valid relative MWV for wind. Use a single talker or an isolated multiplexer. A wind-only source cannot supply GPS or depth. See [navigation fields, validity and waypoint options](nav05.md).
- **USB** defaults to `BW_USB=Diagnostics`. A short line is printed each second, ten different lines in rotation. `Sentences` selects relative MWV instead. `BW_USB_VTG=1` with Sentences adds VTG on new valid RMC with both speed and course. `Capture` requires Listener and copies raw input bytes, including possible positions. Keep logs private.
- **External 0183** is off by default. `BW_TX3=1` enables MWV only on D14 through its own isolated talker. No implied relay of other sentences. Missing wind suppresses MWV. Verify the display's own expiry behavior. `BW_TX2` is rejected. Never connect the two talker outputs together.
- **CAN** remains opt-in. Use only the dependency download steps in the [pinned library guide](gateway-build.md#reproduce-the-build). Use [sheet 10](wiring05/can.png) and this sketch. Verify that the shield leaves D50-D53 and the configured chip select free, then set `BW_SPI_CLEAR=1`, `BW_CAN=1`, `BW_CAN_MHZ` (8 or 16), `BW_CAN_UNIQUE`, `BW_CAN_MFG` and `BW_CAN_PRODUCT` with a verified identity. The gateway emits apparent wind PGN 130306, including unavailable values when wind fails. A 100 ms slot can repeat a 500 ms sample. No GPS, steering or heading PGNs are emitted.
- **Service** defaults to USB-only when forced with `BW_SERVICE=1`. The optional hardware selection requires `BW_SERVICE_PIN=1` with the [service pin shown on sheet 11](wiring05.md#11-12--bench-and-service) grounded at boot. Leave it open otherwise. D15 is the NMEA receiver. D22 is an LCD data line. With all interfaces disconnected, use `STATUS` and `SHOW`. For persistence, back up the device and reserve 64 unused bytes via `BW_EEPROM_BASE`, disabled by default. Start on a spare with a fresh range. The [two-slot record](watchdog-eeprom.md#reserve-and-provision-64-bytes) stores bow tenths, smoothing ms, calm cm/s and MWV period ms. Use `SET 0 1000 50 500` for an example digital configuration, verify with `SHOW`, then `SAVE` within 30 seconds. Wait for `VERIFIED`. Do not reuse older wiring instructions.
- **Watchdog** is off by default. [Qualify the reset path](watchdog-eeprom.md#qualify-the-reset-path-first) before `BW_WATCHDOG=1` with `BW_RESET_HANDOFF=1` (direct) or `2` (preserved GPIOR0). Include display initialization time and external hardware inhibit in any reset test. The two-second watchdog allows one retry and selects passive recovery on a repeated watchdog reset.

### USB diagnostic key

| Fields | Meaning |
| --- | --- |
| `reason` / `warn` | Reason 0 startup, 1 valid, 2 failed, 3 stale, 4 range, 5 calm, 6 variable, 7 configuration. Additive warnings 1 rapid turn, 2 speed change, 4 vane, 8 cups |
| `sid` / `seq` / `strength` | Wind sample identifiers and vector strength percent. 255 means no valid SID |
| `deg10` / `raw10` / `cmps` | Filtered and raw degrees in tenths and speed in cm/s. −1 unavailable |
| `good` / `faults` / `rx` | Sensor pair successes, errors and incoming valid relative MWV count |
| `loopUs` / `lateMs` / `missed` | Worst loop gap, worst MWV delay and missed output slots |
| `txDrop` / `usbDrop` / `canDrop` | D14, USB and CAN transport losses |
| `wdt` / `retry` / `store` / `gen` | Watchdog armed, retry consumed, configuration state and generation |
| `rmc` / `gga` / `dpt` / `bad` | Accepted RMC, fixes, combined depth and invalid frame counters |
| `sog10` / `cog10` / `depth10` / `fix` | Tenths of knots, degrees and metres. −1 unavailable. Zero fix means unavailable |
| `imu` / `imuFail` / `page` / `ref` | Tilt valid, bus failure count, page 1-4 and selected true track or −1 |
| `roll10` / `pitch10` / `mag10` | Tenths of degrees. −9999 for missing tilt and −1 for missing magnetic heading |

## How the earlier work carries forward

The 2023 Mega RMC-to-VTG sketch supplied the panel layout requirements, receiver UART, dial, motion addresses and sensor goals. Related TFT and sensor experiments informed the UTFT choice, motion display and failure tests. The character display and separate GPS experiments helped distinguish variant wiring. The earlier wind converters, receiver and test sketches informed checksum, talker, speed-unit and replay tests. Unrelated projects and library examples stay outside the firmware.

The new parser reads real RMC fields, preserves knots and uses radians for waypoint projection. It replaces the old unfilled speed and heading fields, placeholder wind text and fixed demonstration positions. No private destination is included. The knob adjusts a display reference. The previous experimental steering prompts and synthetic route messages are excluded. Magnetic heading is explicitly uncalibrated. This is an integration for bench validation, with no autopilot output.

The nonblocking sensor and 0183 library remains in [src](../src). The sketch carries its own copy of the v0.4 wind, storage, watchdog and CAN scheduling modules so a copied Arduino example builds on its own. The test runner compares those files with the earlier example. The new UART wrapper, panel and CAN product information are specific to v0.5.

## Verification

```sh
python -B tests/v05/run.py
python -B tests/v05/compile.py --utft /path/to/UTFT --can-libs build/can-avr
python -B tests/v04/run.py
python -B docs/v04/test_design.py
python -B tests/run.py
```

The [build matrix](../tests/v05/compile.py) uses illustrative identities and EEPROM offsets only for compilation. Optional CAN cases require the pinned libraries. Arduino CLI 1.6.0, AVR core 1.8.8 and UTFT 2.83 compile thirteen configurations, including the guarded watchdog probe. Eleven invalid combinations fail with the expected diagnostics.

| Build | Flash bytes | Static SRAM bytes |
| --- | ---: | ---: |
| USB demo | 18,158 | 1,943 |
| Panel demo | 50,172 | 3,175 |
| Digital panel and TX3 | 58,374 | 3,360 |
| Analog panel and TX3 | 58,380 | 3,360 |
| Digital panel, TX3, EEPROM, watchdog and 16 MHz MCP2515 | 98,382 | 3,761 |

Static SRAM excludes stack and CAN heap allocations. The AVR core, UTFT and pinned CAN stack emit upstream warnings including signed comparisons, unused parameters and an unused AIS encoder shift. Wind uses a different PGN. Verify runtime memory before combining all features on hardware.

The [virtual Mega](../tests/v05/bridge.cpp) received continuous mixed navigation traffic at 4800 baud while injecting sensor timeouts, a missing IMU and timer rollover. In ten virtual minutes per sensor type each accepted 1,565 RMC updates with no missed acquisition or output slots. Digital sent 1,162 MWV and analog 1,181. The 2 ms peak delay assumes one simulated loop every 3 ms. The model checks TFT write bounds and displayed values, and separate tests check motion recovery. Physical UART, display redraw time, rail current, wiring, watchdog, sensor response, heading calibration and receiver behavior remain unverified.
