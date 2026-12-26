# Arduino boat wind sensors

## WindBridge05 · Mega 2560 colour panel

**[Launch the LCD simulator](https://fantuz.github.io/arduino-boat/)** · [Offline Windows kit with compiler, uploader and USB drivers (ZIP)](https://fantuz.github.io/arduino-boat/WindBridge05-offline.zip) · [SHA-256](https://fantuz.github.io/arduino-boat/WindBridge05-offline.zip.sha256) · [Windows tool sources](https://fantuz.github.io/arduino-boat/Windows-sources.txt) · [All four LCD pages](docs/lcd05.png) · [Controls and NMEA replay](docs/lcd05.md)

Click the knob to cycle through the four pages, scroll over it to change the reference, or open Replay to try your own NMEA log. The demo runs in your browser without a Mega.

For offline use, extract the whole ZIP and open `WindBridge05-simulator.html`. Keep the extracted files together. The simulator opens the wiring guide, all 12 diagrams, the printable PDF and the LCD preview directly from disk.

**To compile on Windows**, double-click `Compile.cmd` in the extracted folder. The kit includes a portable Arduino CLI, the Mega 2560 toolchain, the editable v0.5 sketch and seven library folders. Compiling needs no installation, internet or connected board. UTFT 2.83 is supplied under CC BY-NC-SA 3.0 for noncommercial use.

**Every physical upload backs up flash and EEPROM first.** After confirmation, `Upload.cmd` verifies a fresh backup under `%USERPROFILE%\WindBridge-Backups`. A failed backup blocks the upload. If programming or verification fails after writing starts, the tool tries once to restore and verify both memories from that exact backup. Keep USB connected until it reports the result. A broken connection or power loss can prevent recovery. See the [recovery guide](docs/firmware-recovery.md#automatic-recovery-after-a-failed-upload) for the result codes and manual steps.

**To review an upload**, open [`operation.log`](docs/firmware-recovery.md#read-the-operation-log) in the backup folder printed on screen. It records both verification passes, the upload result and any automatic recovery. Keep it with the private backup.

**To upload by USB**, read `Arduino/START.html` or the [offline upload guide](docs/lcd05.md#upload-to-the-mega-2560-by-usb). Try `.\Upload.cmd test` without a board first. A real upload replaces the running sketch. Use a spare Mega and keep the original box disconnected until identified and preserved. The kit includes AVRDUDE and signed Arduino, Genuino and WCH CH340/CH341 driver packages. Installing a missing driver may require administrator approval.

[Download v0.5 branch](https://github.com/fantuz/arduino-boat/archive/refs/heads/feature/windbridge-v0.5.zip) · [v0.4 versus v0.5](docs/families.md) · [Setup and tests](docs/windbridge05.md) · [Bench acceptance record](docs/bench05.md) · [Wiring guide](docs/wiring05.md) · [12-page wiring PDF](docs/wiring05/windbridge05.pdf) · [Pre-power checklist](docs/wiring05/checklist.png)

**Power off before moving from v0.4. Remove the D22 strap and the old D16 talker. Disconnect the sensor adapter from D18/D19.** The panel uses D22 for LCD data and D16 for RS-485 TX. Follow the current encoder drawing. Check the shield and level conversion first. Keep the original unit intact.

[Download the latest wiring PDF and all 12 diagrams](https://fantuz.github.io/arduino-boat/WindBridge05-wiring.zip). Changing [Pins.h](examples/WindBridge05/Pins.h) on the v0.5 branch automatically rebuilds the guide and drawings. Match the pin map code on each sheet with the guide for your build before wiring.

Open [WindBridge05](examples/WindBridge05/WindBridge05.ino) on a spare Mega. The default is a USB-only wind demo at 115200 baud. [Profile.h](examples/WindBridge05/Profile.h) lets you test each part before selecting the complete panel. This branch adds live apparent wind to the graphical navigation display, keeps [RX3 and optional USB VTG](docs/nav05.md), and includes the [encoder, page switch and LSM9DS1](docs/motion05.md). No steering commands are emitted.

![WindBridge05 overview and new Mega pin assignments](docs/wiring05/ports.png)

Use only the [v0.5 sheets](docs/wiring05.md) for this sketch. All sections below describe earlier, independently selectable examples. Their pin assignments differ.

## v0.4 development branch

[Wiring guide and pin checklist](docs/wiring04.md) · [Print eight Mega wiring sheets](docs/wiring04/windbridge04.pdf) · [Find an older sketch across disks](docs/sketch-search.md)

Both bridges are available in this tree. [Download this branch](https://github.com/fantuz/arduino-boat/archive/refs/heads/feature/windbridge-v0.4.zip) and install it once as the BoatWind Arduino library. Select a sketch under **File → Examples → BoatWind**. Avoid installing two copies of the same library. [The v0.2.0 tag](https://github.com/fantuz/arduino-boat/tree/v0.2.0) remains the exact release snapshot.

| Sketch | Purpose |
| --- | --- |
| [WindBridge04](examples/WindBridge04/WindBridge04.ino) | Mega 2560 development build. USB-only demo by default. [Configuration and bench guide](docs/windbridge04.md) |
| [WindBridge](examples/WindBridge/WindBridge.ino) | Unchanged v0.2 Mega 2560 bridge. Digital sensors and TX2 by default |
| [DigitalWind](examples/DigitalWind/DigitalWind.ino) and [AnalogWind](examples/AnalogWind/AnalogWind.ino) | Original Mega and Uno sensor commissioning tools |

WindBridge04 adds circular averaging, plausibility checks, a hardware watchdog, persistent calibration and an optional [MCP2515 NMEA 2000 gateway](docs/gateway-build.md). The watchdog, EEPROM, CAN and external 0183 transmitter require explicit setup. Hardware qualification remains open. Use a spare Mega and [preserve the original box](docs/firmware-recovery.md).

![WindBridge04 interface map for a spare Mega 2560](docs/wiring04/ports.png)

Choose [automatic RS-485](docs/wiring04/automatic.png), [manual digital](docs/wiring04/manual.png) or [manual analog](docs/wiring04/analog.png). Separate drawings cover [NAVMAN capture](docs/wiring04/listener.png), [0183 transmission](docs/wiring04/talker.png), [isolated CAN](docs/wiring04/can.png) and [USB simulation or service](docs/wiring04/bench.png). The adapter and NAVMAN examples depend on the actual hardware. The earlier sketch and its board remain unidentified.

**Why keep both?** The feature branch keeps unfinished work off `main`. The separate folders keep both sketches selectable after a future merge. Both use the same acquisition and 0183 code in [src](src). [v0.4-only modules](examples/WindBridge04/src) live inside their sketch, following the [Arduino sketch layout](https://docs.arduino.cc/arduino-cli/sketch-specification/). The library metadata remains at the last released version until a release is prepared.

## v0.2.0 baseline

**v0.2.0** adds [WindBridge](examples/WindBridge/WindBridge.ino) for the **Mega 2560**. It combines two wind sensors into one apparent-wind NMEA 0183 sentence, or listens to an existing instrument. Start with USB and a disconnected bench. The firmware has passed simulations and AVR builds. Sensor timing, electrical interfaces and the actual receiver still need a hardware check.

[NAVMAN and Arduino integration](docs/integration.md) · [Simulator and capture](tools/README.md) · [Timing results and tests](tests/README.md) · [Four related projects](docs/reference-projects.md)

[Roadmap](docs/roadmap.md) · [v0.4 design and reference models](docs/v0.4.md) · [Watchdog and settings](docs/watchdog-eeprom.md)

## Try WindBridge v0.2

1. In Arduino IDE install the [release ZIP](https://github.com/fantuz/arduino-boat/archive/refs/tags/v0.2.0.zip) with **Sketch → Include Library → Add .ZIP Library**. Open **File → Examples → BoatWind → WindBridge** and select Arduino Mega 2560.
2. For a USB-only trial, change `#define BOAT_SOURCE Digital` to `#define BOAT_SOURCE Demo` in [BridgeConfig.h](examples/WindBridge/BridgeConfig.h). Upload and watch the 115200 baud console. The angle crosses 0° and a simulated outage exercises stale-data suppression.
3. For real sensors, commission them with an original example below first. Select `Digital` or `Analog`, set the vane revision, adapter direction and bow offset, and measure the analog reference if used. WindBridge never changes a Modbus address.
4. For an existing NMEA source, choose `Listener` and `#define BOAT_USB Capture`. Check the exact model and the [isolated interface wiring](docs/integration.md) before connecting anything. **WIND 3100 and REPEAT 3100 use the white lead in opposite directions.**

The default Digital profile reads every 500 ms. It sends valid relative MWV to USB and TX2 at 2 Hz. TX2 needs a separate NMEA talker interface. A vane at 65.5° and cups at 3.7 m/s give this line followed by CR/LF.

```text
$WIMWV,65.5,R,7.2,N,A*10
```

## Original sensor examples

Both original sketches read once per second on **5 V Mega 2560 or Uno R3** and print to USB. Choose the sketch that matches the label on your anemometer. The same sensor wiring works with WindBridge on the Mega.

| Wind speed | Direction | Arduino sketch | Wiring |
| --- | --- | --- | --- |
| SEN0483 · Modbus RTU | SEN0482 V1 or V2 | [DigitalWind](examples/DigitalWind/DigitalWind.ino) | [RS-485 pair](docs/digital-wind.png) |
| SEN0170 · 0–5 V | SEN0482 V1 or V2 | [AnalogWind](examples/AnalogWind/AnalogWind.ino) | [Analog + RS-485](docs/analog-wind.png) |

[Print both wiring sheets](docs/wiring.pdf) · [Adapt a shield or bare board](docs/adapters.md) · [Bench tests](tests/README.md)

### Run a sensor example

1. Install the BoatWind library as above. All examples share the library under [src](src).
2. Open **File → Examples → BoatWind** and select the matching sketch. Choose the board from Arduino AVR Boards. Upload by USB.
3. Disconnect power before wiring. Use one RS-485 adapter with the UART pins shown below. Supply the sensors from a separate regulated, fused 12 V source. Keep 12 V away from Arduino I/O and 5V pins.
4. Follow the sensor-specific steps below. Set Serial Monitor to **115200 baud** and **Newline**. Commands are uppercase.

The drawings show a [DFR0845](https://wiki.dfrobot.com/dfr0845/) as one reference adapter. Check other boards against the [adapter notes](docs/adapters.md) before connecting. Both sketches default to automatic direction and 9600 baud, 8N1 on the sensor bus.

| Arduino | Sensor UART TX | Sensor UART RX | USB console |
| --- | --- | --- | --- |
| Mega 2560 | D18 / TX1 | D19 / RX1 | Serial |
| Uno R3 | D3 | D2 | Serial |

### DigitalWind · one RS-485 pair

**Both sensors ship at Modbus address 2. Keep them physically separate until the speed sensor answers at address 3.** The sketch starts in `BOTH` mode. An error is normal while a sensor is absent.

1. Connect **only the SEN0483**. Send `SPEED2`, spin the cups and check that the reading changes. If there is no response, try `SPEED3`. Skip the write if the cups already respond there.
2. With only the cups connected and `SPEED2` returning valid readings, send `SET SPEED 3` on one line. This is the only command that writes a setting. It changes the address of the device at ID 2. Software cannot distinguish the vane from the cups at that address.
3. Polling pauses after the write attempt. Cycle sensor power, then send `SPEED3` even if the acknowledgment was missing. Verify the cups respond. If they do not, check ID 2 again with the vane still unplugged.
4. Turn off USB and sensor power. Connect the vane at ID 2 and the cups at ID 3. Restart. Use `VANE2` for a vane-only check or `BOTH` for the pair.

![SEN0483 and SEN0482 on one RS-485 bus](docs/digital-wind.png)

### AnalogWind · one analog input and one RS-485 vane

Leave the vane at ID 2. The SEN0170 has a **voltage output** on yellow. Fit 10 kΩ between yellow and A0, and 20 kΩ between A0 and GND. Insulate the blue lead. Tie the sensor supply return to Arduino GND. The common return bypasses the reference adapter’s isolation.

Set `ADC_REF_V` to the measured Arduino 5 V rail. The sketch restores sensor voltage by multiplying A0 volts by 1.5, then converts to m/s using 6 × sensor volts. At a 5.00 V reference, 2.50 V on yellow gives about 341 counts and 15.0 m/s. An open lead can appear as calm wind. No Modbus address write is needed.

![SEN0170 voltage divider and SEN0482 RS-485 connection](docs/analog-wind.png)

### Check the vane and output in the original examples

Point the vane nose at its white index. Rotate clockwise by a quarter turn as viewed from above. Both sketches start with V2 after reset. Send `V1` or `V2` to change the interpretation until the next reset.

| Vane | Raw value near 90° | Conversion at register 0 |
| --- | --- | --- |
| [SEN0482 V2](https://wiki.dfrobot.com/sen0482/docs/19708) | 900 | Tenths of a degree, wrap 360° to 0° |
| [SEN0482 V1](https://wiki.dfrobot.com/sen0482/docs/19224) | 4 | 16 sectors of 22.5° |

A sample from the digital pair looks like this.

```text
wind_deg=65.5 speed_mps=3.7 vane_raw=655 speed_raw=37
```

The angle is measured clockwise from the sensor index. The example does not calculate true wind. A failed reading produces an `INVALID` line for that cycle instead of reusing the last good value. In AnalogWind, `speed_raw` is the ADC count.

## Build and extend

From the repository root with Arduino CLI and the `arduino:avr` core installed, compile a sketch. For DigitalWind and AnalogWind only, replace `mega` with `uno` for the classic Uno R3.

```sh
arduino-cli compile --library . --fqbn arduino:avr:mega examples/DigitalWind
arduino-cli compile --library . --fqbn arduino:avr:mega examples/AnalogWind
arduino-cli compile --library . --fqbn arduino:avr:mega examples/WindBridge
python tests/run.py
```

The original examples use [WindPort](src/WindPort.h) and [BoatWind](src/BoatWind.cpp). WindBridge uses [MegaPort](examples/WindBridge/MegaPort.h), [non-blocking acquisition](src/BoatAcquisition.cpp), an [NMEA listener](src/BoatNmeaInput.h) and an [independent output timer](src/BoatNmeaOutput.h). All three sketches share [sensor conversions and CRC](src/WindProtocol.h). For another adapter, record pin routing, direction control and grounding in [the adapter notes](docs/adapters.md).

To regenerate the drawings, install Python with ReportLab and put Poppler’s `pdftoppm` on PATH. Run `python docs/render_wiring.py` from the project root.

Sensor details are in DFRobot’s [SEN0483 protocol](https://wiki.dfrobot.com/sen0483/docs/20112), [SEN0482 pinout](https://wiki.dfrobot.com/sen0482/) and [SEN0170 voltage example](https://wiki.dfrobot.com/sen0170/docs/18076).
