# WindBridge05 controls and motion

Use a spare [Mega 2560](https://docs.arduino.cc/resources/pinouts/A000067-full-pinout.pdf) with all vessel controls disconnected. The optional inputs below are for display and diagnosis. They produce no actuator commands. Inspect the actual shield, switch contacts and sensor module before connecting them. Leave the original box intact.

## Connect the knob and page key

Enable `BW_CONTROLS=1` in [Profile.h](../examples/WindBridge05/Profile.h) to test the controls alone. `BW_PANEL=1` enables the display, controls and motion together by default.

Use [sheet 03 and the current Mega pin assignments](wiring05.md#03--rotary-encoder-and-button) for the wiring. The signal names below match [Pins.h](../examples/WindBridge05/Pins.h).

| Mega signal | Dry-contact device | What to check |
| --- | --- | --- |
| `encoderA` | Encoder A | Old knob input 1 |
| `encoderB` | Encoder B | Old knob input 2 |
| Logic GND | Encoder common | Keep Serial1 free of adapters |
| `pageButton` | Momentary page button to logic GND | Normally open, active low. Can use the knob switch if isolated from A and B |

Disconnect USB and all other supplies before changing wires. Identify the common, A, B and switch contacts with a continuity meter. The sketch uses internal pull-ups. Check the voltage and output circuit of any powered encoder board before substituting it. Remove the old Serial1 wind adapter connections. WindBridge05 puts the wind transceiver on Serial2.

The [decoder](../examples/WindBridge05/src/Controls.h) latches at both 00 and 11, matching a TWO03 encoder. Each pair of legal phase transitions changes the local reference by one degree. A jump across both phases loses the partial step. If clockwise decreases the reference, power off and swap A and B. A knob with different detents may move two steps per click. The page button must settle for 30 ms. Holding it at boot does not select a page. Pressing it later cycles through wind, navigation, motion and diagnostics.

## Connect the LSM9DS1

Enable `BW_MOTION=1` to test the IMU independently. The [driver](../examples/WindBridge05/MegaMotion.h) uses the AVR Wire library. It needs no SparkFun library or interrupt wire. Confirm the chip is an **LSM9DS1**. Other IMUs can use different registers even on the same connector.

| Mega side | Bidirectional I²C level shifter | 3.3 V module side |
| --- | --- | --- |
| D20 / SDA | High-side data ↔ low-side data | SDA |
| D21 / SCL | High-side clock ↔ low-side clock | SCL |
| 5 V logic rail | HV reference | Keep 5 V off the low side |
| Regulated 3.3 V supply sized for the load | LV reference | 3.3 V input on a compatible breakout |
| Logic GND | Common reference | GND |

This example assumes a 3.3 V breakout and a common-ground translator for open-drain I²C. Check bus pull-ups on both sides and the breakout's power wiring. Mega pull-ups can expose an unprotected chip to 5 V. A board with verified onboard translation and regulation may have different connections. Check both chip selects for I²C mode and the address straps **on the low side**. Use the [ST electrical and pin specifications](https://www.st.com/resource/en/datasheet/lsm9ds1.pdf#page=10) and the module schematic.

| Function | 7-bit address when strap high | Alternate low | Register 0x0F must return |
| --- | --- | --- | --- |
| Accelerometer and gyro, SDO_A/G | `BW_IMU_AG=0x6B` | 0x6A | 0x68 |
| Magnetometer, SDO_M | `BW_IMU_M=0x1E` | 0x1C | 0x3D |

Both addresses must respond correctly before the driver writes configuration registers. The driver assumes exclusive use of these two addresses. It configures ±2 g, ±245 degrees/s and ±4 gauss, enables block data update and consumes a complete first sample before publishing measurements. See the [address tables](https://www.st.com/resource/en/datasheet/lsm9ds1.pdf#page=30) and [register maps](https://www.st.com/resource/en/datasheet/lsm9ds1.pdf#page=38).

## Interpret and test the readings

1. Orient the sensor using the **accelerometer** axes. X points toward the bow, Y toward port and Z up. On a stationary, level bench, roll and pitch should approach zero and gyro rates should be small. Lowering starboard should increase roll. Raising the bow should increase pitch.
2. The driver reverses the magnetometer X axis to align with the accelerometer, then projects the field onto a horizontal plane. See [ST figure 1](https://www.st.com/resource/en/datasheet/lsm9ds1.pdf#page=10) and [LSM9DS1 axis alignment](https://github.com/Reefwing-Software/Reefwing-AHRS). Rotate clockwise through a level quarter turn well away from magnets, motors and steel. Check for an increase near 90° modulo 360°. Verify the direction again after a modest tilt.
3. Treat `MAG uncal` as a rough magnetic indication only. It lacks vessel calibration and declination correction. Acceleration and magnetic interference can distort readings even inside the checks. Avoid using it to steer. The gyro is a body-rate readout. There is no integrated gyro heading.
4. Tilt readings are suppressed outside 0.75–1.25 g and when the component perpendicular to X falls below 0.1 g. Magnetic heading also requires a field of 10–110 µT and at least 2 µT horizontal. An unavailable heading can coexist with valid tilt.
5. With power off, disconnect the module. On the next boot the motion values should stay unavailable and IMU faults should rise while wind, NMEA reception and the knob continue. Reconnect only with power off. Verify recovery on a spare and check worst-case loop timing while the display refreshes.

The driver starts a sample every 100 ms and attempts at most one register operation per loop. Each [Wire wait](https://github.com/arduino/ArduinoCore-avr/blob/master/libraries/Wire/src/Wire.cpp) uses a 1,500 µs timeout with peripheral reset. A register read includes a pointer write and a read, so the total loop can take longer. A failed transfer, bad identity, unfinished sample after 80 ms or 500 ms without a new complete frame clears the readings and schedules a retry after two seconds. [Host tests](../tests/v05/controls.cpp) exercise these paths with simulated bus faults. Verify real voltage levels, clock stretching, impedance, reset behavior and motion response on the actual hardware.
