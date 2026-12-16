# WindBridge04 · Mega 2560 bench guide

This is the v0.4 development sketch. Use a spare [Mega 2560](https://docs.arduino.cc/hardware/mega-2560/) and keep the [original box](firmware-recovery.md) separate. The default build needs no CAN libraries, writes no EEPROM, arms no watchdog and drives only USB. Physical timing, isolation, reset behavior and display acceptance need bench verification.

[Choose a wiring diagram](wiring04.md) · [Eight-sheet bench PDF](wiring04/windbridge04.pdf) · [USB simulator and D22 jumper](wiring04/bench.png)

## Run it over USB

1. Install the BoatWind library from this branch. In Arduino IDE open **File → Examples → BoatWind → WindBridge04**. Select Mega 2560. [WindBridge](../examples/WindBridge/WindBridge.ino) remains the earlier sketch. The v0.2.0 release ZIP contains only the earlier examples.
2. Leave D22 open and all field wiring disconnected. Upload the default profile to the spare. Open the USB monitor at **115200 baud**. The 20-second demo crosses 0°, simulates calm, pauses observations for three seconds and recovers. Gaps in MWV are intentional.
3. Set `BW_USB` to `Diagnostics` in [Profile.h](../examples/WindBridge04/Profile.h) to see raw and filtered angles, quality, drop counts and timing. The demo exercises the same filter, age limit and MWV formatter as the real inputs.

From the repository root the equivalent offline build is

```sh
arduino-cli compile --library . --fqbn arduino:avr:mega examples/WindBridge04
```

To build a digital sensor bench with USB diagnostics and TX2 off, use

```sh
arduino-cli compile --library . --fqbn arduino:avr:mega --build-property "compiler.cpp.extra_flags=-DBW_SOURCE=Digital -DBW_USB=Diagnostics" examples/WindBridge04
```

## Choose a source

| `BW_SOURCE` | Inputs | Initial filter and low wind gate |
| --- | --- | --- |
| `Demo` | Synthetic wind only | 1 s, 0.50 m/s |
| `Digital` | [SEN0482 ID 2 and SEN0483 ID 3](digital-wind.png) | 1 s, 0.50 m/s |
| `Analog` | [SEN0482 ID 2 and SEN0170 on A0](analog-wind.png) | 1 s, 0.80 m/s |
| `Listener` | Isolated NMEA 0183 receiver on D15 RX3 | Both bypassed initially. Input already uses the bow as reference |

- For sensors, use Serial1 at 9600 8N1, D18 TX1 and D19 RX1. Commission the cups via [DigitalWind](../README.md#digitalwind--one-rs-485-pair) first. Confirm V1 or V2, the measured analog reference, the divider and [adapter direction](adapters.md). `BW_DE_PIN=-1` means automatic. Use 7 only for verified D7 enable wiring. Verify that hardware bias keeps drivers off during reset.
- `BW_USB=Sentences` prints checksummed relative wind. `Diagnostics` uses the USB port for counters. `Capture` requires `Listener` and copies RX3 directly to USB. D14 is unwired. Sensor modes can monitor RX3 without using it to replace a failed sensor.
- `BW_TX2=1` enables a separate external 0183 talker on D16 at 4800 8N1. Verify the receiving interface and the [NAVMAN model](integration.md) first. Never parallel talkers. TX2 and CAN are independent. Both are rejected in Demo and Capture builds.
- `BW_CAN=1` requires an isolated MCP2515 interface, three pinned libraries and a verified identity. Follow the [gateway build and wiring guide](gateway-build.md). This implementation uses the Mega for both acquisition and CAN. The separate controller described in the design remains an alternative for later testing.

The [wind algorithm](v0.4.md) updates only on a new completed observation. The sensor cycle is 500 ms, the first MWV slot is 125 ms after startup with sensors and the default output period is 500 ms. Bow correction runs once before the filter. Speed is instantaneous. The stream stops on invalid wind by default. Both outputs check age against 1500 ms. Set the receiver's own timeout as well.

## Save calibration on a spare

Leave `BW_EEPROM_BASE=-1` to use build defaults. For persistent settings reserve **64 consecutive bytes** of verified, unused EEPROM. The base must fall in 0–4032. Back up the device first. Do not assume any range is free. The [two-slot format](watchdog-eeprom.md#reserve-and-provision-64-bytes) validates CRC, ranges and consecutive generations. A missing or ambiguous configuration selects passive mode. Unrecognized data is never initialized automatically.

1. Set the verified base in the build. With power off and field interfaces disconnected, ground **D22** and boot the spare. Alternatively compile with `BW_SERVICE=1`. The built-in LED stays on. All field UARTs, CAN and the watchdog stay off. Commands are accepted only over USB at 115200 with a line ending.
2. Send `STATUS` and `SHOW`. Check `writable=1`. An empty store shows the profile defaults until the first save. Passive recovery without the service selection is read-only.
3. Stage a complete tuple. The example below represents a 15.0° bow reading, 1 s filter time constant, 0.50 m/s gate and 2 Hz MWV.

```text
SET 150 1000 50 500
SHOW
SAVE
```

4. Check the staged values before `SAVE`. The preview expires after 30 seconds. Send one command per line and wait for each response. Wait for **VERIFIED** before resetting. A save updates the inactive slot one byte at a time, validates the new record and leaves the old generation intact. A failed save requires inspection. No settings take effect on live outputs during editing.
5. Reboot in service mode to verify `SHOW` and `STATUS`. Power off, remove the jumper, clear `BW_SERVICE` if forced and restart. Use separate reserved ranges if switching between sensor profiles with different calibration. The firmware stores neither the selected source nor any transmit permissions.

| Field in `SET` | Allowed integers |
| --- | --- |
| Bow reading, tenths of a degree | 0–3599. Ignored in Listener |
| Direction smoothing time constant, ms | 0–10000. Zero bypasses smoothing |
| Calm threshold, cm/s | 0–200. Zero bypasses the gate. After calm, recovery needs 10 cm/s above the threshold |
| MWV period, ms | 250, 500 or 1000 |

Store state codes are 0 disabled, 1 range error, 2 waiting for EEPROM, 3 erased, 4 invalid, 5 loaded, 6 saving, 7 verified and 8 error. A 4 Hz MWV setting can repeat the same 2 Hz observation. Neither that repeat nor CAN's 100 ms schedule changes the sample timestamp.

## Hardware watchdog

`BW_WATCHDOG=0` is the default. On a qualified spare only, `BW_WATCHDOG=1` requires one verified startup path below. The [reset checklist](watchdog-eeprom.md#qualify-the-reset-path-first) covers the watchdog fuse, safe driver state, bootloader, retained SRAM and independent recovery access. Ordinary Mega USB bootloaders may clear the cause before application startup.

| `BW_RESET_HANDOFF` | Required behavior before the sketch |
| --- | --- |
| 1 | Application starts first with original MCUSR intact |
| 2 | Qualified bootloader preserves original reset flags in GPIOR0, disables the watchdog early and leaves the retained token intact |

The startup hook captures the flags and disables the short post-reset timeout. Once qualified, the hardware watchdog resets after nominally 2 s without a feed. Every 100 ms the main loop votes on serviced work. Sensor failure, queue congestion and offline CAN are handled outcomes. A stalled transaction or output scheduler eventually withholds its vote. A blocked loop cannot feed the watchdog. The first confirmed watchdog reset consumes one retry. A repeated reset, lost cause or damaged warm-start token leaves USB-only recovery. Inspect the fault before a deliberate cold start. Do not rely on USB reset to replenish a retry.

## Read diagnostics

One page prints per second, six pages in rotation. The LED stays on in passive mode and latches on software transport drops or a failed progress vote. Verify the receiver independently. A healthy LED cannot establish that data arrived.

| Keys | Meaning |
| --- | --- |
| `reason` | 0 startup, 1 valid, 2 source failure, 3 stale, 4 out of range, 5 calm, 6 dispersed, 7 bad configuration |
| `warn` | Additive flags. 1 rapid turn, 2 speed step, 4 check vane, 8 check cups. Advisory only |
| `sid`, `seq` | CAN observation ID, 255 unavailable, and local sequence. Repeated outputs retain both |
| `deg10`, `raw10`, `cmps`, `strength` | Tenths of a degree, raw tenths, cm/s, vector length in percent. −1 marks an unavailable measurement |
| `good`, `faults`, `rx` | Completed sensor pairs, failed cycles and accepted incoming relative MWV |
| `loopUs`, `lateMs`, `missed` | Worst loop gap, worst MWV deadline delay, skipped MWV slots |
| `txDrop`, `usbDrop`, `canDrop` | Skipped or aborted transmissions, including USB capture bytes when congested |
| `wdt`, `retry`, `store`, `gen` | Watchdog armed, retry consumed, settings state, generation |

## Verify locally

```sh
python -B tests/v04/run.py
python -B tests/v04/compile.py
python -B tests/v04/compile.py --can-libs build/can-avr
python -B docs/v04/test_design.py
python tests/run.py
```

The first command runs the real C++ logic and sketch on a simulated Mega. It needs Python 3.8+ and a C++17 compiler. The compile commands use Arduino CLI and the AVR core. The third also needs the [pinned libraries](gateway-build.md). It uses illustrative identities for compilation only. No command uploads to a board. The last two commands exercise the design model and original regression suite.

## Results before hardware testing

With Arduino CLI 1.6.0 and Arduino AVR Boards 1.8.8, all ten Mega profiles compiled and all five deliberately invalid configurations failed with the expected diagnostics. The three representative builds below show static usage. Measure the remaining SRAM under load because the CAN library also allocates memory at runtime.

| Build in `tests/v04/compile.py` | Flash bytes | Static SRAM bytes |
| --- | ---: | ---: |
| `default` · USB demo | 15,826 | 1,275 |
| `can16` · digital, TX2, EEPROM, watchdog, 16 MHz MCP2515 | 62,198 | 2,234 |
| `can8` · listener, 8 MHz MCP2515 | 57,472 | 1,667 |

With all warnings enabled, the AVR core and NMEA2000 library reported unused parameters. The pinned library also emitted a shift-width warning in [AIS PGN 129038](https://github.com/ttlappalainen/NMEA2000/blob/bbcd60fbc484e0d4b69406ea34c51acd2f754d8f/src/N2kMessages.cpp#L1445). WindBridge04 uses PGN 130306 and never calls that AIS function.

The [sketch simulation](../tests/v04/bridge.cpp) ran each sensor profile for ten virtual minutes with dropped sensor replies, clock rollover and continuous 4800 baud input. Each accepted 11,076 complete input MWV sentences with zero missed acquisition or MWV slots and zero software output drops. Intentional suppression during faults left 1,162 digital and 1,181 analog output sentences. The worst deadline delay was 2 ms with the simulated loop called every 3 ms. This measures scheduler behavior under that assumption. Actual Mega loop timing and CAN load remain open.

Under the same toolchain, all eleven original example builds produced byte-identical application HEX files when compared with [v0.2.0](https://github.com/fantuz/arduino-boat/tree/v0.2.0). Keep v0.4-specific modules in the sketch's own `src/` directory to preserve this isolation.

Repeat the [hardware acceptance plan](../tests/README.md#hardware-acceptance-plan) with a logic analyzer, real sensors and an independent receiver. Include deliberate watchdog resets on a qualified spare, interrupted saves and [CAN loss tests](nmea2000.md#bench-acceptance-before-any-vessel-trial). Keep steering and other actuators disconnected during development.
