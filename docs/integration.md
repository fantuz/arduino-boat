# Legacy WindBridge integration plan

> **Scope**
> This page describes the earlier `examples/WindBridge` firmware and its TX2-era wiring. It is retained for source comparison and old installations. For the Mega colour panel, use the [WindBridge05 guide](windbridge05.md), [v0.5 wiring](wiring05.md) and [v0.5 bench record](bench05.md). In v0.5, Serial2 uses D16 and D17 for the wind sensors, while Serial3 uses D15 for NMEA 0183 input and optional D14 for output.

For WindBridge04 use the [v0.4 settings and drawings](wiring04.md), including [receive-only capture](wiring04/listener.png) and [transmission to a separate input](wiring04/talker.png). The settings below apply only to the earlier WindBridge.

The earlier Mega 2560 bridge has two jobs. It can replace the wind sentence that a separate Arduino box once read, or observe the old instrument to find out exactly what that box received. **Identify the front-panel model and connector before using any wire colour.**

| Goal | Source setting | USB setting | TX2 |
| --- | --- | --- | --- |
| Test with just the Mega and a laptop | `Demo` | `Sentences` | Off |
| Identify the NAVMAN feed, including unknown messages | `Listener` | `Capture` | Off |
| View counts and errors | `Listener` | `Diagnostics` | Off by default |
| Check converted MWV on USB | `Listener` | `Sentences` | Off by default |
| Supply a separate receiver with converted apparent wind | `Listener` with `BOAT_RELAY 1` | `Sentences` | MWV only |
| Replace the old feed with new sensors | `Digital` or `Analog` | `Sentences` or `Diagnostics` | MWV only |

Set these in [BridgeConfig.h](../examples/WindBridge/BridgeConfig.h) and recompile. Capture overrides all other choices and disables sensor polling and TX2. No profile transmits on Serial3. The hardware UART transmitter there is disabled and D14 must remain disconnected.

## 1. Choose the route by model

### NAVMAN WIND 3100 as the source

The [WIND 3100 installation manual, p. 16](https://www.instructionsmanuals.com/sites/default/files/2019-06/Navman-WIND_3100-en.pdf#page=16) assigns MWV and VPW to the white output. Black is the NMEA common and power negative. Yellow takes RMC, VHW and VTG for boat data. The instrument [gets wind from its masthead unit or NavBus](https://www.instructionsmanuals.com/sites/default/files/2019-06/Navman-WIND_3100-en.pdf#page=11). There is no documented MWV wind input on yellow. This firmware does not emulate the masthead electronics or NavBus.

```text
WIND 3100                 Isolated 0183 listener           Mega 2560
white NMEA OUT ---------> input A/+    |    logic OUT ---> D15 RX3
black NMEA common ------> input B/-    |    logic GND ---- GND
                                       |    logic supply per module
yellow, NavBus and masthead wiring remain separate          D14 TX3 open
```

This example assumes a listener rated for single-ended input and a non-inverted, 5 V Mega-compatible UART output. Verify the actual module's terminal names and supply. Keep the field common on the isolated side. [Actisense, section 9 case 1](https://actisense.com/wp-content/uploads/2021/01/Everything-you-need-to-know-about-NMEA-0183-1.pdf#page=13) shows the single-ended connection. If the old Arduino still listens, check loading and that both receivers work, or use a buffered isolated splitter. A passive listener still adds electrical load.

A flashing SIM indicator means the [instrument is generating test data](https://www.instructionsmanuals.com/sites/default/files/2019-06/Navman-WIND_3100-en.pdf#page=5). Label any such recordings. With a failed head there may be no valid relative MWV at all. Use the offline simulator to test the box independently.

### NAVMAN REPEAT 3100 as the destination

On this model the [white, yellow and green leads are inputs 1, 2 and 3](https://www.instructionsmanuals.com/sites/default/files/2019-06/Navman-REPEAT_3100-en.pdf#page=11), with black as common. Use one free input via an isolated talker explicitly compatible with that single-ended listener. With the bridge streaming, [use NMEA selection](https://www.instructionsmanuals.com/sites/default/files/2019-06/Navman-REPEAT_3100-en.pdf#page=10) to detect the input and enable the desired items. The [function table](https://www.instructionsmanuals.com/sites/default/files/2019-06/Navman-REPEAT_3100-en.pdf#page=12) lists **200 for MWV speed** and **230 for MWV direction**. VPW functions 250/260 describe speed parallel to the wind. They cannot supply the apparent angle/speed pair.

Treat any other model as unknown until its own connector and supported input sentences are confirmed.

## 2. Connect the Mega on an isolated bench

```text
Digital sensors                                    Mega 2560
SEN0482 ID 2 + SEN0483 ID 3 <-> RS-485 adapter <-> D18 TX1 / D19 RX1

Analog speed option
SEN0482 ID 2 <----------------> RS-485 adapter <-> D18 TX1 / D19 RX1
SEN0170 yellow ---------------> 10k/20k divider -> A0

Independent instrument ports
Existing talker ----> isolated 0183 listener ----> D15 RX3
Box or REPEAT input <------- isolated 0183 talker <--- D16 TX2
Laptop <------------------------------------------ USB Serial
```

| Mega function | Serial profile | Notes |
| --- | --- | --- |
| Serial1, D18 TX and D19 RX | 9600 8N1 | Use the [digital](digital-wind.png) or [analog](analog-wind.png) sheet. Set digital cups to ID 3 with only the cups connected using [DigitalWind](../README.md#digitalwind--one-rs-485-pair). |
| A0, analog cups only | AVcc reference | Measure the 5 V rail and set `referenceVolts`. An open lead can look like calm wind. Reserve the ADC for WindBridge. |
| Serial3, D15 RX | 4800 8N1 initially | Dedicated incoming listener. Use one source per input. |
| Serial2, D16 TX | 4800 8N1 initially | Logic input of a dedicated 0183 talker. D17 RX2 unused. Leave the talker disconnected during capture. |
| Serial over USB | 115200 8N1 | Sentences, diagnostics or raw capture, one mode at a time. |

Power down before wiring. Keep 12 V, RS-232 and field signals off the logic pins. Confirm logic voltage, polarity and isolation at both ends. Never ground a differential talker's B/− output unless the manufacturer explicitly permits that connection. A sensor RS-485 shield alone establishes no NMEA compatibility. See [adapter profiles](adapters.md) and [Actisense wiring cases](https://actisense.com/wp-content/uploads/2021/01/Everything-you-need-to-know-about-NMEA-0183-1.pdf#page=11).

[Ordinary NMEA 0183](https://www.nmea.org/nmea-0183.html) uses 4800 baud with one talker per line. The two baud settings here are independent starting values. Verify the actual feed. Keep the **old output and new TX2 on separate circuits**. Use a multiplexer or a break-before-make selector if both sources must reach one input. Avoid any path back to the source.

## 3. Capture the earlier interface

1. Compile the listener below. Check that TX2 is disconnected. Connect the isolated listener to the confirmed output, then open the Mega USB port at 115200. Close Serial Monitor before running the [capture tool](../tools/README.md).
2. Record at least a minute, ideally at rest, with changing speed, through the 359°/0° boundary and after loss of wind input. Save the exact bytes outside the repo. Captures may include vessel positions.
3. Note the talker prefix, baud, framing, angle reference, units, precision, checksum, CR/LF, sentence order and interarrival times. Check for both MWV references and other sentences the old box depended on. Measure the receiving box's timeout with a controlled silence.
4. Use `Diagnostics` to compare counters. A checksum error or a true-only stream can explain an empty apparent-wind display. Raw capture also preserves messages that fail validation.

```sh
arduino-cli compile --library . --fqbn arduino:avr:mega --build-property "compiler.cpp.extra_flags=-DBOAT_SOURCE=Listener -DBOAT_USB=Capture" examples/WindBridge
```

## 4. Match the Arduino box

**External input.** Connect the dedicated TX2 talker to the old box's verified 0183 input in place of the old source. If only a logic-level input exists, verify its voltage, polarity, isolation and UART first. On the bench, replay a private capture from an independent transmitter with [simulate.py](../tools/README.md), then try the synthetic faults, then switch to live sensors. Compare decoded values and timeout behavior in all three cases. Replay uses fixed pacing. The original arrival times cannot be recovered from a raw file.

**Software integration.** When the old sketch becomes available, find its original baud and serial object, sentence filters, units, timeouts, output forwarding and any blocking reads. Keep one owner of each incoming byte. The following function can consume a dedicated stream on the receiving Arduino. In an existing dispatcher, call `wind.feed(c, now)` in the existing byte loop instead. Check freshness every loop, including during silence.

```cpp
#include <Arduino.h>
#include <BoatNmeaInput.h>

BoatWind::NmeaInput wind;
bool readWind(Stream &input, float &angleDeg, float &speedMps) {
  const uint32_t now = millis();
  for (uint8_t i = 0; i < 24; ++i) {
    const int c = input.read();
    if (c < 0) break;
    wind.feed(char(c), now);
  }
  if (!wind.fresh(now, 1500)) return false;
  angleDeg = wind.angleDeg();
  speedMps = wind.speedMps();
  return true;
}
```

On `false` mark both fields unavailable. A `true` return means a usable pair exists, potentially the same pair as last time. Use the result of `feed` for an event on each new valid relative sentence. If the box already handles MWV, prefer testing its current parser first.

## 5. Confirm the data contract

- Incoming MWV must have a valid XOR checksum and CR/LF. Relative `R` with status `A` updates apparent wind. Units `N`, `M` and `K` become m/s internally. A relative `V` clears validity immediately. Corruption, theoretical `T` or a separate VPW never refreshes it. VPW, RMC, VHW and VTG are counted only. The listener accepts multiple standard talker prefixes, so isolate the desired feed before using a mixed stream.
- Outgoing MWV is relative wind only, with one decimal place and a checksum. Choose `Talker::WI` or `II`, `WindUnits::Knots` or `MetersPerSecond`, and `periodMs` in `output()`. Start at 500 ms. The default is silence on invalid data. Use `InvalidPolicy::SendV` only after testing the receiver with empty angle and speed fields. An old display that freezes on silence needs its own expiry handling.
- Set `bowOffsetDeg` to the clockwise angle reported when wind comes directly from the bow. Verify 0°, 90° starboard, 180° astern and 270° port. Leave it zero for an already corrected input. Select V1 for the 16-sector vane. Output resolution cannot improve physical accuracy.
- Each successful pair must pass range, CRC and timing checks. The pair timestamp is the cycle start. A previous pair may be sent while a new acquisition is pending. A detected failure invalidates it immediately. The default expiry is 1500 ms. The 200 ms skew limit compares observed reply or ADC times, without knowing the sensors' internal sampling times.
- Listener relay requires `BOAT_RELAY 1`. It regenerates MWV at the configured cadence. It drops every other sentence. If the old box needs the entire stream, retain its original feed via a splitter or provide a separate validated multiplexer.

Finish with the [hardware acceptance tests](../tests/README.md). The actual NAVMAN model, old sketch, physical adapters and receiver timeout remain open items for installation.
