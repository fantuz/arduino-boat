# Simulated bench tests

Run these commands in a POSIX shell from the repository root with a C++17 compiler.

```sh
set -eu
build=$(mktemp -d)
for board in __AVR_ATmega2560__ ARDUINO_AVR_UNO; do
  for sketch in DIGITAL ANALOG; do
    c++ -std=c++17 -Itests/mock -Isrc -D"$board" -D"$sketch" \
      tests/bench.cpp src/BoatWind.cpp -o "$build/bench"
    "$build/bench"
  done
done
```

Each executable runs a real sketch against scripted Modbus frames, USB commands,
an analog input and a simulated clock. Keep assertions enabled. These tests check
logic only. Verify serial timing, adapter polarity and calibration on hardware.
