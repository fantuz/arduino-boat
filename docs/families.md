# WindBridge04 and WindBridge05 families

WindBridge04 is the smaller, headless wind/NMEA gateway and the stable safety-feature baseline. WindBridge05 carries that wind core forward into the colour-panel project, with a different Mega pin allocation, richer navigation input and a much larger test and offline-tooling surface.

| Area | WindBridge04 | WindBridge05 |
| --- | --- | --- |
| Best fit | Headless wind converter, listener or gateway | Current colour wind/navigation panel and integration target |
| Wind sources | USB demo, SEN0482 + SEN0483, SEN0482 + SEN0170, or incoming MWV | The same four modes and the same wind filtering/acquisition rules |
| Wind sensor UART | Serial1: D18 TX1 and D19 RX1 | Serial2: D16 TX2 and D17 RX2 |
| NMEA 0183 input | D15 RX3; MWV listener or byte-preserving capture | D15 RX3; MWV plus RMC, GGA, DPT and DBT parsing, or byte-preserving capture |
| External NMEA 0183 output | Optional TX2 on D16; MWV only | Optional TX3 on D14; MWV only. `BW_TX2` is rejected |
| USB default and options | MWV sentences by default; diagnostics or capture are optional | Diagnostics by default; optional MWV sentences, derived USB VTG, or capture |
| User interface | USB console and status LED | Four-page 480 × 320 TFT, rotary encoder, page button, USB diagnostics and browser simulator |
| Extra inputs | Wind and NMEA only | Encoder on D19/D18, button on D2, LSM9DS1 on D20/D21, and navigation/depth on RX3 |
| Service selection | D22 strap sampled at boot | Forced USB service is preferred; optional A15/D69 selector. D22 belongs to the LCD |
| EEPROM and watchdog | Opt-in two-slot settings and one-retry hardware watchdog | The same modules, plus a guarded USB-only watchdog acceptance profile |
| NMEA 2000 | Optional MCP2515; apparent-wind PGN 130306 | The same PGN, but the TFT/touch/SD assembly must also leave SPI and D53 clear |
| Generated wiring | Eight sheets and a PDF | Twelve sheets, PDF, pin-map code and pre-power checklist |
| Test and field tooling | C++ virtual Mega, reference models and AVR profile builds | Adds WebAssembly/browser simulation, four LCD screenshots, sanitizer/fuzz runs, portable Windows builds, and guarded backup/restore/upload |
| Mega resources | Fits the smaller headless profiles | The panel and CAN profiles are much larger. CI caps release builds at 110,000 flash bytes and 4,096 bytes of static SRAM; stack, heap, power and temperature still need hardware tests |

## Representative build cost and timing

Using the pinned Arduino CLI 1.6.0 and AVR core 1.8.8, the headless v0.4 demo uses 15,826 flash bytes and 1,275 bytes of static SRAM; its representative digital/CAN build uses 62,198 and 2,234. The v0.5 USB demo uses 18,158 and 1,943, the panel demo uses 50,172 and 3,175, and the combined panel/TX3/EEPROM/watchdog/CAN profile uses 98,382 and 3,761.

Those are compile-time figures, not proof of runtime headroom. Static SRAM excludes the stack and CAN heap. On the host timing model, both families showed a 2 ms peak deadline delay with a simulated loop every 3 ms and no missed acquisition/output slots. WindBridge05 also carried mixed navigation traffic, sensor timeouts, a missing IMU and timer rollover. Physical UART timing, TFT redraw, rail current, temperature, CAN load and real sensor response remain bench items.

## What WindBridge05 inherits

WindBridge05 retains the v0.4 circular averaging, plausibility checks, calm handling, non-blocking acquisition, MWV scheduling, two-slot EEPROM records, watchdog retry policy and apparent-wind PGN 130306 gateway. CI compares the copied safety modules with WindBridge04 and runs both profile families. The important v0.5 changes are port allocation, the panel/UI layer, navigation parser, motion input and packaging; it is not a replacement wind algorithm.

Neither family computes true wind or sends steering commands. Both keep external NMEA 0183 transmission, CAN, EEPROM and the watchdog opt-in until the matching hardware and settings are verified.

## Migration is not pin-compatible

Power down before changing any connection.

- Remove the v0.4 D22 service strap. WindBridge05 drives D22 as LCD DB8.
- Remove the v0.4 D16 NMEA talker. WindBridge05 uses D16 for the RS-485 sensor transmitter.
- Move the wind adapter from D18/D19 to D16/D17. WindBridge05 uses D18/D19 for the encoder.
- Keep the isolated NMEA receiver on D15.
- D14 changes from unused to the optional v0.5 NMEA output.
- D7 and A0 retain the manual RS-485 direction and analog-cups roles.
- Recheck D50–D53 and the ICSP signals against the actual TFT shield before enabling CAN.

Use the [v0.4 wiring guide](wiring04.md) only with WindBridge04 and the [v0.5 wiring guide](wiring05.md) only with WindBridge05. The generated pin-map code on the v0.5 sheets must match the sketch being compiled.

## Why keep both sketches and a frozen branch

Keeping `WindBridge04` and `WindBridge05` as separate Arduino examples in one tree is useful: they share the BoatWind library and safety tests without hiding their incompatible pin maps. The frozen `feature/windbridge-v0.4` branch remains a historical reference, while v0.5 can evolve without rewriting that checkpoint. A new feature that belongs to both families should first be implemented in shared or clearly mirrored modules and covered by both test suites; panel-specific work should remain in WindBridge05.
