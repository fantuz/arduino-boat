# BoatWind roadmap

[Download the frozen v0.2.0 source](https://github.com/fantuz/arduino-boat/archive/refs/tags/v0.2.0.zip) · [Preserve an older box](firmware-recovery.md) · [Explore the v0.4 design](v0.4.md)

| Milestone | Status | Evidence needed |
| --- | --- | --- |
| [v0.2.0](https://github.com/fantuz/arduino-boat/tree/v0.2.0) | Published baseline | [Software timing results](../tests/README.md), original wiring sheets, simulator, capture and three Arduino examples |
| v0.3 | Legacy compatibility, awaiting the original box | Identified board, private recovery record and comparison with the actual receiving sketch or instrument |
| [v0.4](windbridge04.md) | Mega 2560 implementation on the development branch, host-tested and compiled | Fault tests on a spare board, calibration results and independent decoding on an isolated CAN backbone |
| v1.0 | Installation candidate | Repeatable bench and onboard results for the selected sensors, adapters and receiving instrument |

Work on v0.4 can proceed while the earlier box is missing. Use a separate development board for new firmware. Keep the old unit available as a reference.

## v0.3 · Reconstruct the legacy interface

1. **Identify before power-up.** The box may date from around 2021. Photograph both sides of the PCB, chip labels, USB interface, jumpers, shield markings, connectors and cable destinations. Record supply and ground arrangements. The year alone cannot identify a processor or bootloader.
2. **Preserve the original.** Follow the [read-only recovery procedure](firmware-recovery.md). Keep any original files, two independently checked reads where supported, settings, photos and board-specific logs outside the public repo. Missing source or a protected chip still permits comparison through the ordinary instrument interface.
3. **Identify the source and receiver separately.** The [NAVMAN integration plan](integration.md) distinguishes WIND 3100 output from REPEAT 3100 input. Document whether the box listens, forwards or originates data. Verify electrical isolation, logic levels, polarity and loading with the actual adapter. Allow one talker per 0183 circuit.
4. **Measure the original behavior.** Use [passive recording](../tools/README.md) with no parallel transmitter. Record baud, talker IDs, checksum and line endings, MWV reference and units, any VPW or depth dependency, update intervals, startup sequence and response to loss of data. USB timestamps estimate arrival intervals. Use an instrument on the wire for precise timing.
5. **Test compatibility.** On the bench feed the same decoder a private replay and a synthetic equivalent. Start with WI, apparent MWV, knots and CR/LF. Check the first sentence after boot, several consecutive lines, 359° → 1°, bad checksums, true wind, status V, silence, speed changes and recovery. Compare at 1, 2 and 4 Hz. Confirm the receiver expires old wind. Keep steering and actuators disconnected.

Publish only a sanitized interface profile and original synthetic regression cases. A stock multi-serial sketch or a shared autopilot example can suggest fields to test. Neither establishes the contents of the original board.

## v0.4 · Priorities and implementation order

| Priority feature | First deliverable on a spare | Acceptance evidence |
| --- | --- | --- |
| [Circular wind averaging](v0.4.md#circular-wind-averaging) | Time-based direction filter with bypass | Crosses the bow correctly, quantifies lag, handles reversals and reseeds after loss |
| [Hardware watchdog](watchdog-eeprom.md#qualify-the-reset-path-first) | Qualified reset path and main-loop progress checks | Recovers from a stalled loop, tolerates absent sensors and stops repeated rebooting |
| [EEPROM configuration](watchdog-eeprom.md#reserve-and-provision-64-bytes) | Two versioned records with a verified save | Interruptions preserve one valid configuration or select passive recovery |
| [Sensor plausibility](v0.4.md#sensor-plausibility) | Separate hard errors, low confidence and advisory flags | Faults clear the pair, real gusts and steady wind remain observable |
| [NMEA 2000 gateway](nmea2000.md) | Isolated one-way apparent wind output using PGN 130306 | Independent CAN decoder agrees with MWV and detects stale wind without disrupting the serial side |

Build the common wind decisions first. In parallel, qualify reset behavior and EEPROM allocation on the selected spare, and test the CAN mapping against a decoder. Enable live outputs only after each path passes its own bench checks. Keep all five features in scope for v0.4.

## v1.0 · Installation checks

- Verify power conditioning, fusing, supply return paths, isolation and startup behavior during a measured supply dip. Decide on voltage monitoring and brownout thresholds after identifying the regulator and board.
- Record final RS-485 direction control, cable, termination, sensor IDs, ADC reference, vane revision and bow offset. Check the four cardinal relative angles and at least two speeds against a reference.
- Repeat the [performance and 24-hour soak plan](../tests/README.md) under simultaneous sensor, serial and CAN load. Log worst sample age, queue drops, resets, timing and loss recovery. Include a timer rollover in simulation.
- Verify the downstream display identifies the intended source and reports missing wind. Start onboard trials as an independent display alongside a trusted reference. Keep a documented way to disconnect the new unit and restore the previous arrangement.

These milestones describe an instrument project. Any future use for automatic steering requires a separate assessment and independent failure testing.
