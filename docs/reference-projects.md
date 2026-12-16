# Wind interfaces compared

**Start bench testing at one MWV sentence every 500 ms.** The [WindBridge test line](../tests/README.md) is 26 bytes including CR/LF. At 4800 baud, 8N1, it takes 54.2 ms on the wire, or 10.8% of one output at 2 Hz. The [NMEA 0183 bus](https://www.nmea.org/nmea-0183.html) has a single talker. Check the full byte budget if a multiplexer adds other sentences.

| Project | What controls the timing | Decision for WindBridge |
| --- | --- | --- |
| modbus-wind | 500 ms default poll in NMEA mode | Start at 2 Hz and avoid waiting for a missing reply in the main loop |
| HALSER | 500 ms sensor interval, 100 ms CAN transmission | Track sample age separately from output cadence |
| NMEA0183 | Caller schedules messages, serial output is buffered | Reserve a complete sentence before queuing and check input status |
| NMEA2000 | PGN 130306 has a 100 ms reference period | Keep CAN timing and hardware separate from the legacy serial link |

These are source-level comparisons of pinned revisions. We did not benchmark the other projects or link their code into v0.2. Their defaults do not establish which sentences a particular NAVMAN accepts.

## bareboat-necessities/modbus-wind

This [MIT-licensed](https://github.com/bareboat-necessities/modbus-wind/blob/509fad6c928de847ed2efd09cd53f38126e55684/LICENSE) host tool targets the SEN0658. Its [NMEA mode](https://github.com/bareboat-necessities/modbus-wind/blob/509fad6c928de847ed2efd09cd53f38126e55684/apps/sen0658_poll.cpp#L302-L307) defaults to a 500 ms poll interval and 10 ms between requests. It reads [four blocks in sequence](https://github.com/bareboat-necessities/modbus-wind/blob/509fad6c928de847ed2efd09cd53f38126e55684/src/sen0658.cpp#L36-L80), with [synchronous response waits](https://github.com/bareboat-necessities/modbus-wind/blob/509fad6c928de847ed2efd09cd53f38126e55684/src/modbus_rtu.cpp#L83-L126). Wind shares a block starting at `0x01F4` and the program divides speed by 100.

Use 2 Hz as a comparison point. Keep separate deadlines for the two sensors and the output so a silent vane cannot stall transmission. Follow the [SEN0483](https://wiki.dfrobot.com/sen0483/docs/20112) speed scale of tenths of a metre per second and check the [SEN0482](https://wiki.dfrobot.com/sen0482/docs/19708) vane revision before decoding direction.

## hatlabs/HALSER-wind-interface

The [ESP32-C3 bridge](https://github.com/hatlabs/HALSER-wind-interface/blob/1e520942f61b4081ee6d540e66befcc6768d32c9/README.md#L1-L14) takes Autonnic MWV input at [500 ms by default](https://github.com/hatlabs/HALSER-wind-interface/blob/1e520942f61b4081ee6d540e66befcc6768d32c9/README.md#L111-L120). Its [NMEA 2000 sender](https://github.com/hatlabs/HALSER-wind-interface/blob/1e520942f61b4081ee6d540e66befcc6768d32c9/src/sender/n2k_senders.h#L53-L92) repeats wind every 100 ms and expires individual channels after five seconds. Ten transmissions can represent only two new measurements per second.

Borrow the separate freshness checks. Test loss and recovery of each channel independently. The five-second expiry belongs to that application. Signal K and CAN are outside v0.2. The [licence section](https://github.com/hatlabs/HALSER-wind-interface/blob/1e520942f61b4081ee6d540e66befcc6768d32c9/README.md#L201-L203) references a file we could not verify at this revision.

## ttlappalainen/NMEA0183

The [MIT-licensed](https://github.com/ttlappalainen/NMEA0183/blob/f53d33e22c4f5da6528355bb3c2ae26f2ee0204e/NMEA0183Messages.cpp#L1-L23) library provides [buffered serial output](https://github.com/ttlappalainen/NMEA0183/blob/f53d33e22c4f5da6528355bb3c2ae26f2ee0204e/NMEA0183.cpp#L31-L55). Its MWV writer [defaults to talker II](https://github.com/ttlappalainen/NMEA0183/blob/f53d33e22c4f5da6528355bb3c2ae26f2ee0204e/NMEA0183Messages.h#L479-L488) and emits metres per second with status `A`. The [MWV parser](https://github.com/ttlappalainen/NMEA0183/blob/f53d33e22c4f5da6528355bb3c2ae26f2ee0204e/NMEA0183Messages.cpp#L766-L798) converts knots and km/h but accepts four fields without checking the fifth field for invalid status.

Keep explicit validity checks in the legacy listener. A correct checksum alone cannot establish that a reading is usable. Keep true and apparent wind separate.

## ttlappalainen/NMEA2000

The [MIT-licensed](https://github.com/ttlappalainen/NMEA2000/blob/eecaea54bbbac0641d88d565f31ac9b9675cb0dd/src/NMEA2000.h#L1-L24) library encodes [PGN 130306](https://github.com/ttlappalainen/NMEA2000/blob/eecaea54bbbac0641d88d565f31ac9b9675cb0dd/src/N2kMessages.h#L5045-L5078) using m/s, radians and a wind reference. Its [100 ms period comment](https://github.com/ttlappalainen/NMEA2000/blob/eecaea54bbbac0641d88d565f31ac9b9675cb0dd/src/NMEA2000.cpp#L305-L311) applies to CAN wind data. Applications must [service the stack frequently](https://github.com/ttlappalainen/NMEA2000/blob/eecaea54bbbac0641d88d565f31ac9b9675cb0dd/src/NMEA2000.h#L2690-L2714) even when only sending.

Defer this to a separate CAN interface. A classic Mega would need a CAN controller, transceiver and [matching driver](https://github.com/ttlappalainen/NMEA2000/blob/eecaea54bbbac0641d88d565f31ac9b9675cb0dd/src/NMEA2000_CAN.h#L215-L245). For an eventual bridge, test that 90° apparent maps to π/2 radians with the apparent reference preserved.

## Suggested legacy listener replay

Append CR/LF to each synthetic line and feed it to a bench input. The first three represent roughly the same apparent wind. The fourth is invalid despite its correct checksum. The last reports true wind and must never refresh an apparent sample.

```text
$WIMWV,65.5,R,7.2,N,A*10
$IIMWV,65.5,R,3.7,M,A*0C
$WIMWV,65.5,R,13.32,K,A*13
$IIMWV,65.5,R,3.7,M,V*1B
$IIMWV,65.5,T,3.7,M,A*0A
```
