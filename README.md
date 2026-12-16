# Arduino boat wind sensors

Two draft Arduino examples read wind speed and direction once per second. Both use the DFRobot SEN0482 vane. Choose the sketch that matches the label on your anemometer.

| Wind speed | Direction | Arduino sketch | Wiring |
| --- | --- | --- | --- |
| SEN0483 · Modbus RTU | SEN0482 V1 or V2 | [DigitalWind](examples/DigitalWind/DigitalWind.ino) | [RS-485 pair](docs/digital-wind.png) |
| SEN0170 · 0–5 V | SEN0482 V1 or V2 | [AnalogWind](examples/AnalogWind/AnalogWind.ino) | [Analog + RS-485](docs/analog-wind.png) |

[Print both wiring sheets](docs/wiring.pdf) · [Adapt a shield or bare board](docs/adapters.md) · [Bench tests](tests/README.md)

These are bench examples for the **5 V Mega 2560 and Uno R3**. Each prints to USB. Physical sensor and adapter tests are still pending. Keep the boat’s electronics disconnected. NMEA output is reserved for a later integration.

## Run an example

1. Download this repository as a ZIP. In Arduino IDE choose **Sketch → Include Library → Add .ZIP Library** and select the ZIP. Both examples share the BoatWind library under [src](src).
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

## Check the vane and output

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

From the repository root with Arduino CLI and the `arduino:avr` core installed, compile either example. Replace `mega` with `uno` for the classic Uno R3.

```sh
arduino-cli compile --library . --fqbn arduino:avr:mega examples/DigitalWind
arduino-cli compile --library . --fqbn arduino:avr:mega examples/AnalogWind
```

The [port layer](src/WindPort.h) controls the bus. [BoatWind.cpp](src/BoatWind.cpp) checks the frames and converts measurements. The examples select the hardware and decide when to sample. For another adapter, record the pin routing, direction control and grounding in [the adapter notes](docs/adapters.md).

To regenerate the drawings, install Python with ReportLab and put Poppler’s `pdftoppm` on PATH. Run `python docs/render_wiring.py` from the project root.

Sensor details are in DFRobot’s [SEN0483 protocol](https://wiki.dfrobot.com/sen0483/docs/20112), [SEN0482 pinout](https://wiki.dfrobot.com/sen0482/) and [SEN0170 voltage example](https://wiki.dfrobot.com/sen0170/docs/18076).
