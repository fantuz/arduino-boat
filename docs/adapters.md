# RS-485 adapter notes

A shield and a bare module can perform the same job. Use one transceiver at the Arduino end of the half-duplex sensor bus. Verify the hardware revision before selecting a profile.

For WindBridge04 use [automatic direction](wiring04/automatic.png), [manual digital](wiring04/manual.png) or [manual analog](wiring04/analog.png). Set `BW_DE_PIN` in [Profile.h](../examples/WindBridge04/Profile.h). The examples below use the earlier configuration syntax.

## Automatic direction

The original three sketches start with this setting. WindBridge uses the Mega column below and keeps its adapter selection in [BridgeConfig.h](../examples/WindBridge/BridgeConfig.h).

```cpp
const BoatWind::Adapter ADAPTER = {-1, true};
```

The negative pin disables software direction control. The reference [DFR0845](https://wiki.dfrobot.com/dfr0845/) handles switching internally. Its Gravity lead follows the host labels in [DFRobot’s wiring table](https://wiki.dfrobot.com/sen0658/docs/21685).

| Gravity lead | Mega 2560 | Uno R3 |
| --- | --- | --- |
| T · green | D18 / TX1 | D3 / TX |
| R · blue | D19 / RX1 | D2 / RX |
| + · red | 5V | 5V |
| − · black | GND | GND |

On the **sensor side**, yellow is A/+ and green is B/− for the SEN0482 and SEN0483. Use the polarity documented for the actual adapter. The reference design powers the sensors separately and leaves the DFR0845’s 12 V output and 12V-IN unused. Its field GND joins the sensor supply return. Keep field and Arduino grounds separate in [DigitalWind](digital-wind.png). The [AnalogWind](analog-wind.png) divider intentionally shares a return.

## Manual direction

For an adapter with a single active-high transmit input, the following is an **example** using a free D7. Change the declaration in the chosen sketch after checking the board. Use `false` only for an active-low transmit input.

```cpp
const BoatWind::Adapter ADAPTER = {7, true};
```

On a compatible 5 V module, DI takes Arduino TX and RO drives Arduino RX. If the module permits DE and active-low /RE to be tied together, the joined input selects transmit when high and receive when low. Confirm the supply, logic levels, common reference and pinout first. Separate enable lines require a change to [WindPort.h](../src/WindPort.h).

A shield fixed to D0/D1 shares the USB serial connection on these boards. Reroute its UART or move the console before using these examples. A direction pin must also be free of UART, USB and analog functions in use. For instance, D2 is the Uno software RX pin.

## WindBridge timing

[MegaPort](../examples/WindBridge/MegaPort.h) owns Serial1 and the ADC when analog cups are selected. A board with separate enables needs its own direction logic here. [Acquisition](../src/BoatAcquisition.cpp) checks for a silent interval, queues a whole request, polls the final stop bit, then releases the driver. Each loop returns to the NMEA ports while a reply or ADC conversion is pending. Verify the enable transition and reply turnaround on the actual adapter. The NMEA listener and talker use separate interfaces as shown in the [integration guide](integration.md).

## Original sensor example pseudocode

```text
start with the driver in receive mode
open the sensor UART at 9600 8N1
once per second
    read ID 2 register 0 for direction
    read ID 3 register 0 for speed, or sample A0 with the divider
    if both measurements passed their checks
        report a fresh pair in degrees and metres per second
    otherwise
        report which reading failed and discard the pair

to exchange one Modbus frame
    allow a silent interval and clear late bytes
    enable transmit if software controls the driver
    write the addressed request and wait for the last stop bit
    return to receive mode
    ignore a complete local echo if present
    check timeout, CRC, address, function, length and range
```

DigitalWind has a separate setup command for changing a single isolated speed sensor’s address. Normal acquisition only reads measurements. See [commissioning](../README.md#digitalwind--one-rs-485-pair).

## Record a new adapter

| Item | What to record |
| --- | --- |
| Board | Manufacturer, model, revision, schematic or product link |
| UART | Arduino model, TX, RX, jumper settings and programming switch |
| Transceiver | Automatic or manual, enable pins, active polarity and turnaround time |
| Power | Logic and field voltages, isolation, ground reference and power source |
| Cable | A/B polarity, idle bias, termination switches and cable length |
| Check | Valid replies at each address, both together, loss and recovery |

For long cables use short taps on a twisted-pair trunk. Check existing end termination and idle bias before adding resistors. The [DFR0845 schematic](https://dfimg.dfrobot.com/wiki/17659/DFR0845_gravity-activate-isolated-rs485-to-uart-module_schematics_V1.0.pdf) shows its switchable resistor. See the [TI design guide](https://www.ti.com/lit/an/slla272d/slla272d.pdf) for cable considerations.
