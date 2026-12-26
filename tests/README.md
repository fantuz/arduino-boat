# Testing WindBridge

## Reproduce the offline tests

From the repository root with Python 3.8+ and a C++17 compiler, run one command.

```sh
python tests/run.py
```

Use `python3` where needed. The runner uses a temporary directory, enables assertions and treats compiler warnings as errors. Set `CXX` to a compiler executable to override discovery. Windows can use Visual Studio C++ Build Tools. No board, serial port, pyserial or downloaded test data is required.

- [Original sketches](bench.cpp) run for both Mega and Uno with scripted USB commands, valid and damaged Modbus replies, an address change and analog levels.
- [Acquisition](acquisition.cpp) checks exact requests, CRC, partial frames, echo, exceptions, delayed or absent responses, busy lines, ADC timeout, skew limit, rollover and recovery.
- [Input](input.cpp) checks checksum, length, framing, noise, unit conversion, status, freshness and unrelated data. [Output](output.cpp) checks exact bytes, invalid policy, offset, rounding, missed slots and a simulated hour of 4 Hz scheduling.
- The [simulator](simulator.py) and [capture](capture.py) tests check generated and replayed bytes, pauses, fault records and host interval reporting. The simulator's binary output is also fed into the [actual WindBridge sketch](performance.cpp) via a [mock Mega](mega/Arduino.h). The tests run its `setup()` and `loop()`, including the UART and ADC adapter, USB-only demo, passive capture, diagnostics, listener and opt-in relay.

## Timing results for v0.2.0

**2 Hz is the starting point for the bench.** Each row below is a separate ten-minute virtual run. Serial3 carries continuous valid 4800 baud 8N1 input, or 288,000 bytes, including 11,076 complete 26-byte MWV sentences. Serial2 drains independently at 4800. The test services the sketch every 3 ms and models a 63-byte queue. The 32-bit millisecond clock wraps during the first outage.

The sensor timer stays at 2 Hz. The model sends an eight-byte request at 9600 baud, allows 10 ms turnaround, then sends a seven-byte response at 9600. A0 completes on the next loop. The vane is silent from 60 to 70 s, and digital cups from 200 to 210 s. The relay case uses only the continuous NMEA feed.

| Source | Output Hz | Valid MWV sent | Intentionally silent slots | Maximum age at formatting |
| --- | ---: | ---: | ---: | ---: |
| Digital | 1 | 582 | 18 | 627 ms |
| Digital | 2 | 1162 | 38 | 627 ms |
| Digital | 4 | 2322 | 78 | 627 ms |
| Analog | 1 | 591 | 9 | 624 ms |
| Analog | 2 | 1181 | 19 | 624 ms |
| Analog | 4 | 2361 | 39 | 624 ms |
| Listener relay | 1 / 2 / 4 | 600 / 1200 / 2400 | 0 | 51 ms |

All nine runs processed every complete input sentence. **Maximum schedule lateness was 2 ms**, with zero missed slots or simulated queue drops. A separate passive capture preserved all 288,000 bytes. The normal digital cycle took up to 75 ms, rising to 303 ms with a timeout. The analog case took 42 ms and 267 ms respectively. A timeout is elapsed time across many loop passes. Other UARTs remain serviced.

At the default 2 Hz, the first sensor output slot is 125 ms after startup. The normal digital run reached at most 126 ms sample age at formatting. At the start of each outage the last complete pair was still valid at the first deadline. It was suppressed after the first detected timeout. The age column includes that earlier pair. The 1500 ms age limit is an additional safeguard. At 4 Hz two outputs can carry the same sample.

For 8N1 the wire time in milliseconds is `10000 × bytes / baud`. The 26-byte sample line takes 54.2 ms, or 10.8% of a dedicated 4800 baud link at 2 Hz. The formatter's 29-byte maximum takes 60.4 ms, or 24.2% at 4 Hz. Add serialization, any sensor-internal averaging and receiver latency when estimating display response. Timer lateness measures when formatting starts.

These are repeatable software results under stated timing assumptions. The model does not measure AVR execution time, real interrupts, serial overrun, USB buffering, electrical polarity, sensor response times or receiver acceptance. See [other implementations](../docs/reference-projects.md) for source-level comparisons.

## Legacy WindBridge hardware acceptance plan

This section belongs to the earlier WindBridge timing model. For the Mega colour panel and its D16/D17 sensor bus, D15 receiver and optional D14 output, use the [v0.5 bench acceptance record](../docs/bench05.md) with the [v0.5 wiring sheets](../docs/wiring05.md). Do not carry pin assignments from the [legacy integration page](../docs/integration.md) into v0.5.

1. **Bench only.** Use the [integration routes](../docs/integration.md). Confirm a dedicated 0183 interface for each direction and check the measured logic levels before connecting a Mega. Commission each sensor in the original sketch. Test fixed angles and at least two speeds against a reference.
2. **Start at 2 Hz.** Select `BOAT_USB Diagnostics`. Every second a different page prints at 115200. Record `loopUs` (maximum interval between loop entries), `ageMs` (maximum valid age at formatting), `maxMs` (maximum acquisition time), `skewMs`, `acqMiss`, `lateMs`, `missed`, `txDrop` and `usbDrop`. The LED latches on invalid configuration or software queue drops. The board cannot count every possible hardware or host-side loss.
3. **Verify on the wire.** Measure request end to driver release and first response on the sensor bus. Measure TX2 start-to-start spacing, CR/LF, checksum and age at the far end. A useful initial test target is no missed slots or queue drops and no more than 10 ms scheduling lateness over 30 minutes with healthy inputs. This is a project goal. Adjust the first delay only after measuring sensor turnaround.
4. **Inject failures on an isolated fixture.** Remove each reply separately, inject damaged frames, pause input, send V and T, and restore a valid pair. Check silence or configured V, no false zero wind, no catch-up burst and automatic recovery. Confirm the downstream display actually expires old readings. An open analog lead requires a separate check because 0 V is a valid value.
5. **Compare and soak.** Repeat at 1 and 4 Hz if the receiver supports them. Compare the captured legacy feed and replacement with the same Arduino decoder. Check talker, units, wrap at north, source changes and reboot behavior. Run a 24-hour bench soak before considering installation. Keep real captures private.
