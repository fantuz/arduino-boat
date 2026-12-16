# WindBridge04 on a Mega 2560 with MCP2515

CAN is opt-in. The default `BW_CAN=0` build needs no CAN libraries. The [wind contract](nmea2000.md) describes PGN 130306 and the bench checks. This implementation puts acquisition and CAN on the same Mega. Keep the first tests on a spare board and an isolated bench backbone. Hardware and display behavior remain unverified.

See the [SPI, isolation and test backbone diagram](wiring04/can.png) and [power and termination checks](wiring04.md#prove-the-can-path-separately). The example assumes a logic-powered module with isolated bus power.

## Reproduce the build

Run PowerShell from the repository root with Arduino CLI on PATH. The tested toolchain uses CLI 1.6.0 and the installed `arduino:avr@1.8.8` core. These commands download three unmodified upstream archives into the ignored `build/` directory. They do not install global libraries. Run the download once in a fresh directory. The pinned NMEA2000 revision is 4.22.1. A newer 4.25.1 revision included `<cstdint>` in N2kCZone.h, which failed on this AVR toolchain.

```powershell
$ErrorActionPreference = 'Stop'
$libs = [ordered]@{
  NMEA2000 = 'bbcd60fbc484e0d4b69406ea34c51acd2f754d8f'
  NMEA2000_mcp = '53cf6eae69cb71f9ac87f037ab1dfd3722e98776'
  CAN_BUS_Shield = '0cd860338efb30c3fe963268530bdc726b6783e4'
}
New-Item -ItemType Directory -Force -Path build/can-avr | Out-Null
foreach ($name in $libs.Keys) {
    $rev = $libs[$name]
    curl.exe -fsSL --max-time 30 "https://codeload.github.com/ttlappalainen/$name/zip/$rev" -o "build/$name-$rev.zip"
    if ($LASTEXITCODE) { throw "Download failed for $name" }
    Expand-Archive -LiteralPath "build/$name-$rev.zip" -DestinationPath build/can-avr
}

# Compile only. These sample identity values must be replaced before use.
$flags = '-DBW_SOURCE=Digital -DBW_CAN=1 -DBW_CAN_UNIQUE=123456 -DBW_CAN_MFG=2046 -DBW_CAN_PRODUCT=1'
arduino-cli compile -b arduino:avr:mega --library . --libraries build/can-avr --build-property "compiler.cpp.extra_flags=$flags" examples/WindBridge04
```

Check verbose compiler output for all three paths under `build/can-avr`. The [NMEA2000 stack](https://github.com/ttlappalainen/NMEA2000/tree/bbcd60fbc484e0d4b69406ea34c51acd2f754d8f), [MCP transport](https://github.com/ttlappalainen/NMEA2000_mcp/tree/53cf6eae69cb71f9ac87f037ab1dfd3722e98776) and [CAN driver](https://github.com/ttlappalainen/CAN_BUS_Shield/tree/0cd860338efb30c3fe963268530bdc726b6783e4) are a matched set. The gateway relies on this driver's transmit buffer selection.

## Before powering a bench network

- Verify the nonzero 21-bit unique number, manufacturer and product codes. The build checks numeric ranges only. Never reuse another device's identity. See [NMEA identification and certification](https://www.nmea.org/nmea-2000.html). The prototype uses gateway function 132, class 25, assumes one load equivalency number and starts address claiming at 35. Confirm actual current draw. The last claimed address is not persisted.
- Use a 5 V logic-compatible MCP2515 with a galvanically isolated CAN transceiver and isolated power. The [hardware guide](https://ttlappalainen.github.io/NMEA2000/page_h_w_set_up.html) covers isolation. Verify a 16 MHz crystal or append `-DBW_CAN_MHZ=8` for 8 MHz. The SPI pins are D50 MISO, D51 MOSI, D52 SCK, D53 CS. Leave INT disconnected. Check all shield jumpers and avoid other SPI users during these tests. D7 and D22 remain available to the bridge.
- Keep CS pulled high during reset. Ensure external CAN hardware cannot continue transmitting through a Mega reset. Test shared reset or hardware transceiver inhibit before relying on passive recovery. Opening USB can reset the Mega. Firmware leaves the controller untouched until active startup. Demo and Capture reject CAN. Enable only one source and exclude any loop from a reverse gateway.

## Expected behavior and limits

The driver spends about 40 ms in fixed delays on successful initialization, before normal servicing. An open failure leaves CAN offline until reset. The loop continues acquisition and counts lost slots. Polling handles up to four receive frames per pass. The stack handles discovery, address claim and heartbeat. Normal claim time does not count as a drop.

After claiming, the gateway tries one current wind frame per 100 ms slot. It skips missed slots. The management queue uses TXB2. Wind bypasses the software queue and uses TXB0. A pending wind request is [cancelled via TXREQ](https://ww1.microchip.com/downloads/en/DeviceDoc/MCP2515-Family-Data-Sheet-DS20001801K.pdf#page=16) on replacement, invalidation or after 20 ms, at the next service call. A frame already on the wire cannot be recalled. `canDrop` counts skipped slots, refused submissions and requested aborts. It cannot prove reception.

Verify discovery, SID repeats, NA values, source selection, cable loss, recovery, watchdog resets and worst-case loop gaps with a second active CAN node and an independent decoder. Check runtime SRAM under bus load. The AVR build report excludes heap allocations made by the stack and interrupt stack use. A busy bus can overrun the MCP2515's receive buffers. No hardware qualification or NMEA certification is claimed.
