# Watchdog and saved settings for v0.4

**Opt-in development features.** See the [service commands and build settings](windbridge04.md). Use an identified spare Mega 2560 with an ATmega2560, a verified boot path and an explicitly assigned EEPROM range. The [v0.4 plan](v0.4.md) makes no assumption about the older box. Follow [firmware preservation](firmware-recovery.md) for that board. Leave its EEPROM, bootloader and fuses untouched.

## Qualify the reset path first

The ATmega2560 watchdog uses a separate oscillator. After a watchdog reset it can run at the shortest timeout, about 16 ms. A bootloader that waits for uploads can reset repeatedly before `setup()`. The Arduino [Mega board definition](https://github.com/arduino/ArduinoCore-avr/blob/master/boards.txt) selects STK500v2. Its [watchdog handling](https://github.com/arduino/ArduinoCore-avr/blob/master/bootloaders/stk500v2/stk500boot.c#L511-L529) can clear `MCUSR` before entering the application. Check the actual installed image and fuses. A board name alone cannot establish the reset cause.

1. Require `WDTON` unprogrammed and a verified path that captures reset flags before clearing them. The code running first must save `MCUSR`, clear `WDRF` and disable the watchdog promptly. Use the [avr-libc early startup sequence](https://avrdudes.github.io/avr-libc/avr-libc-user-manual/group__avr__watchdog.html) in `.init3` when the application runs first. A preceding bootloader must handle the short timeout and preserve the cause for the application. Leave the feature off if that handoff is unverified.
2. Verify external bias or hardware enables keep drivers inactive through reset and boot. Test a local override that selects USB-only recovery before arming. If the bootloader itself loops, isolate the spare and restore its known-good image with the previously tested in-system programmer. Check the EEPROM backup before any erase.
3. On every restart clear pending transmissions, samples, timestamps and filter history. Validate settings before starting acquisition. Arm the watchdog in system reset mode at nominal **2 s** once initialization succeeds. Inhibit all field output during boot and passive recovery. In active mode, report wind as unavailable until a fresh valid observation passes all checks. Measure the actual timeout on the bench. See [Microchip sections 12.4 and 12.5](https://ww1.microchip.com/downloads/en/DeviceDoc/ATmega640-1280-1281-2560-2561-Datasheet-DS40002211A.pdf#page=61).

## Feed on program progress

Run every enabled task on each loop pass with bounded work. Every **100 ms** check elapsed time using unsigned subtraction. Feed once from the main loop only if the clock advanced and every required task returned in that window with its due work resolved or a future deadline. Clear the progress flags after each check. Never feed from a timer interrupt, peripheral wait or serial callback.

| Task | Evidence of progress |
| --- | --- |
| Sensors | Schedule both readings every 500 ms. Advance a transaction, wait within its original deadline, or finish it with data or an error. Bound each reply to 250 ms and reject pairs over 200 ms apart. An expired wait must release the driver and finish the cycle. |
| Wind and MWV | Check age and process each new pair once. Advance each due MWV slot even on suppression or a full queue. Default to 500 ms. At age ≥1500 ms from the oldest request, invalidate the sample. Filtering and repeat transmissions cannot refresh it. |
| Optional [CAN gateway](nmea2000.md) | Exclude a disabled gateway. Count a bounded poll, timed backoff or handled bus fault as progress. No received frame, acknowledgement or successful send is required. Keep MWV independent. |

Silent sensors, low wind, bad CRCs and offline peripherals should increment diagnostics without rebooting. A stalled task cannot renew its own deadline by re-entering the same wait. If a required task stays overdue, inhibit output where possible and withhold the feed. A stopped clock or blocked loop also stops feeding.

**Allow one automatic retry.** On confirmed power-on initialize a retry token in `.noinit` SRAM with a signature and complemented value. Verify the bootloader preserves it on warm reset. On the first confirmed watchdog reset consume the retry before restarting. Preserve a spent retry across external reset. A second watchdog reset, ambiguous cause or damaged warm-reset token selects passive recovery. Keep the watchdog disabled, field drivers idle and diagnostics available locally. Require local rearm after inspection or a deliberate cold start. SRAM cannot protect against repeated power failures. Investigate supply dips separately. Never write a boot counter to EEPROM.

## Reserve and provision 64 bytes

The ATmega2560 has **4096 bytes** at EEPROM offsets `0x0000` through `0x0FFF`. The [device header](https://github.com/avrdudes/avr-libc/blob/main/include/avr/iom2560.h) defines the last byte. The [Arduino AVR library](https://github.com/arduino/ArduinoCore-avr/blob/master/libraries/EEPROM/src/EEPROM.h) returns that value plus one from `EEPROM.length()`. Capacity says nothing about ownership. Back up the spare's EEPROM privately, check all other users including gateway libraries, and record a non-overlapping base in the board profile. Require length ≥64 and `0 ≤ base ≤ length − 64` before any access. Slots A and B begin at `base` and `base + 32`. No base is assigned here.

Use unsigned little-endian integers and explicit byte offsets. Avoid compiler-dependent structs. The initial values below are **provisioning suggestions only**. Missing settings never authorize transmission.

| Slot bytes | Schema 1 field | Valid values |
| --- | --- | --- |
| 0–3 | Magic | ASCII `BWCF` |
| 4, 5 | Version, payload length | 1, 8 |
| 6–7 | Reserved | Zero |
| 8–11 | Generation | Start at 0, increment modulo 2³² |
| 12–13 | Bow reading to subtract, tenths of a degree | 0–3599, initially 0 |
| 14–15 | Circular filter time constant, ms | 0–10000, initially 1000, 0 bypasses |
| 16–17 | Low wind threshold, cm/s | 0–200, initially 50 digital or 80 analog, 0 bypasses |
| 18–19 | MWV period, ms | 250, 500 or 1000, initially 500 |
| 20–26 | Reserved | Zero |
| 27–30 | CRC-32/ISO-HDLC over bytes 0–26 | Equivalent to `zlib.crc32(slot[:27])` |
| 31 | Commit marker | `0xA5` |

The analog suggestion uses the upper end of [DFRobot's SEN0170 starting range](https://wiki.dfrobot.com/sen0170/) of 0.4–0.8 m/s. Check both thresholds on the bench. For an MWV listener ignore the bow offset and start with the gate disabled. A 250 ms MWV period repeats observations between 2 Hz acquisitions. Keep source, wiring, transmit permissions, watchdog, CAN and sensor timing in the build profile.

**Load.** Validate the marker, all fields and CRC independently for each slot. Use a sole valid record. With two valid records choose the one whose generation equals the other's plus one modulo 2³². Equal or nonadjacent generations, or no valid copy, require passive recovery. Block automatic overwrites of an unsupported committed version and require explicit migration.

**Save.** Accept an explicit local service request only on the isolated spare with stable power and field outputs disabled. Preview staged values, validate ranges and skip unchanged payloads. Start with A only if all 64 assigned bytes are `0xFF`. Inspect any other unrecognized contents, including interrupted initial provisioning, before trying again. Thereafter update the inactive slot only.

1. Write and verify `0x00` in byte 31. Keep the active slot committed.
2. Update changed bytes 0–30. Read back and compare all 31 bytes, including the recomputed CRC.
3. Write `0xA5` last, wait for readiness, then read and validate the entire slot. Report success only after verification. On failure stay passive and retain the previous copy. Reboot and confirm the selected generation and values before enabling field operation.

Use a single writer, check [EEPROM readiness](https://avrdudes.github.io/avr-libc/avr-libc-user-manual/group__avr__eeprom.html) before each operation and advance one byte per pass with a bounded timeout. Avoid saving wind data, counters or every adjustment. Microchip specifies at least 100,000 erase/write cycles and a typical 3.3 ms CPU write. Verify brown-out protection appropriate to the clock and supply. Two slots cannot prevent arbitrary low-voltage corruption. A chip erase can also erase EEPROM depending on `EESAVE`. See [sections 8.3 and 8.3.2](https://ww1.microchip.com/downloads/en/DeviceDoc/ATmega640-1280-1281-2560-2561-Datasheet-DS40002211A.pdf#page=22) and [the fuse table](https://ww1.microchip.com/downloads/en/DeviceDoc/ATmega640-1280-1281-2560-2561-Datasheet-DS40002211A.pdf#page=327).

## Acceptance tests before deployment

- Run ten minutes per sensor profile with silent sensors, corrupt replies, blocked TX and CAN offline. Expect zero watchdog resets. Repeat through clock rollover. At exactly 1500 ms verify the pair becomes unavailable. Check each active output's invalid-data policy on its next slot and verify no replay after recovery.
- Stall the main loop with interrupts alive, then freeze a single task's deadline. Measure watchdog reset latency, confirm one clean retry and force a second failure. Expect passive recovery, no field traffic and successful local recovery. Repeat with lost reset flags and a damaged token.
- Exercise both slots, generation wrap, invalid ranges with a correct CRC, unknown versions and an out-of-bounds base. Verify no writes outside the reservation and zero writes on unchanged saves.
- Use the [offline storage model](v04/storage.py) to interrupt initial and subsequent saves after each changed byte. Repeat representative cuts on the spare, including during programming. Accept only the complete old or new record, or passive recovery when neither validates. Check supply ramps separately and compare the surrounding EEPROM against the backup.
