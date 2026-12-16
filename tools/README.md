# NMEA 0183 wind simulator and capture

## Simulate wind

Run from the repository root with Python 3.8 or newer. The default command prints 12 checksummed apparent-wind MWV lines to standard output and exits. The angle moves from 350° through 0° as the speed changes in knots. No device is opened by default.

```sh
python tools/simulate.py
python tools/simulate.py --talker II --hz 4 --count 40 --pace
python tools/simulate.py --hz 2 --faults --pace
python tools/simulate.py --replay capture.bin --hz 1 --pace
python tests/simulator.py
```

- `--talker` selects WI (default) or II. `--count` counts generated lines, including faults.
- `--pace` spaces lines at 1, 2 (default) or 4 Hz. Without pacing, stdout gets all bytes immediately.
- `--faults` repeats a 12-line sequence. Line 4 has a bad checksum, 5 is invalid, 6 is theoretical wind, and 7 is VPW. Pacing adds a three-second pause before line 8. Only fresh, valid relative MWV readings should update apparent wind.
- `--replay` copies the input file byte for byte to EOF. Pacing uses LF boundaries and a fixed interval. Original arrival times are unknown. Use a binary pipe or a byte-preserving shell for exact capture. Keep vessel logs private.

## Optional serial bench test

Use a separate bench transmitter matched to the receiver's electrical input. Keep the live boat bus and all other talkers disconnected. On the Mega, feed the test signal through the appropriate interface to RX3. The Mega's main USB console is a different port.

```sh
python -m pip install pyserial
python tools/simulate.py --port COM7 --hz 2 --faults
```

Replace `COM7` with the bench transmitter port. Serial mode always uses 4800 baud, 8N1 and pacing. The simulator sends synthetic wind or captured bytes only. It does not emulate Modbus sensors.

## Record an existing feed

Use WindBridge with `BOAT_SOURCE=Listener` and `BOAT_USB=Capture`. Connect the instrument's NMEA output through a suitable isolated listener to Mega RX3 (D15). Leave TX3 (D14) disconnected. Close the serial monitor. Here `COM8` is the Mega USB port at 115200 baud, separate from the instrument's input rate.

Choose a private directory outside the repository. The raw file can contain vessel positions. Share only the printed summary. The recorder requires pyserial, opens a new file exclusively, and sends no serial data.

```sh
python -m pip install pyserial
python tools/capture.py --port COM8 --seconds 60 --output ../private/navman.bin
python tests/capture.py
```

The file preserves every byte received, including partial lines and checksum errors. Use `simulate.py --replay` on an isolated bench to replay those bytes. Opening USB may reset the Mega. USB buffering or lost bytes can affect the recording.

The summary counts checksummed `$` sentences by talker and type, then groups MWV by reference, status and unit. `?` marks unrecognized fields. The parser accepts CRLF lines up to 82 bytes and groups additional sentence IDs after 128 under `other`. For each talker, `valid_R` counts usable apparent wind readings. The p50 is the median of the latest 512 intervals, and the maximum covers the full run. Both use monotonic host timestamps in milliseconds. Lines received in one USB read share a timestamp. These values estimate arrival cadence and cannot establish the instrument's precise transmission timing.
