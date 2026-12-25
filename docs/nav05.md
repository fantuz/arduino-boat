# Navigation input and local waypoint display

WindBridge05 reads a single isolated NMEA 0183 listener on Mega D15 / RX3 at 4800 8N1. Use one verified talker or a suitable multiplexer. Disconnect vessel controls for all tests. The [navigation decoder](../examples/WindBridge05/src/Nav.cpp) and wind decoder inspect the same stream independently. RMC, GGA and depth update the panel even when the selected wind source is a sensor pair.

## What reaches the panel

| Input | Data used | When it clears |
| --- | --- | --- |
| [RMC](https://receiverhelp.trimble.com/oem-gnss/nmea0183-messages-rmc.html) | Active status A, UTC as HHMMSS, speed over ground in knots and true course over ground. Empty speed or course hides that field | Status V or position mode N clears RMC and waypoint values immediately |
| [GGA](https://receiverhelp.trimble.com/oem-gnss/nmea0183-messages-gga.html) | Fix quality 1-8, satellites in use and optional signed altitude in metres | Quality 0 clears the fix. An empty altitude hides that field |
| [DPT or DBT](https://actisense.com/wp-content/uploads/2020/01/NMEA-0183-Information-sheet-issue-4-1-1.pdf#page=13) | Depth below the transducer in metres. DPT field 1 or DBT field 3 marked M. The DPT offset is ignored | An empty metre value clears depth. Never use this reading as keel clearance |

Each row expires separately after **3 seconds** without a usable update. Depth uses the most recent valid DPT or DBT. A higher-rate GPS feed cannot keep a stale depth reading alive. Silence leaves the wind timeout unchanged. A blank or frozen panel alone cannot tell you whether the input is disconnected.

The decoder accepts two uppercase talker letters, excludes proprietary P prefixes and requires XOR checksum plus CRLF. It allows up to 82 bytes on the wire and less than 1 s per sentence. Bad frames do not refresh readings. It validates the fields it uses. It does not enforce receiver integrity, detect simulation or distinguish two sources of the same sentence type. Verify the source and its mode independently. The speed guard is below 1000 kn and depth is limited to 12000 m.

## Optional outputs

- For local [VTG](https://receiverhelp.trimble.com/oem-gnss/nmea0183-messages-vtg.html) on USB, select a real input profile with `BW_USB=Sentences` and `BW_USB_VTG=1` in [Profile.h](../examples/WindBridge05/Profile.h). A new active RMC needs both speed and course. The legacy VTG format retains the talker, omits the mode suffix, leaves magnetic track empty and converts knots to km/h using 1.852. It never goes to the field talker.
- The optional waypoint is off by default. Supply **both** `BW_WP_LAT` and `BW_WP_LON` as signed decimal degrees only in a private build. South and west are negative. Treat that binary as private too. No supplied waypoint or track is stored in EEPROM. USB Capture can contain raw positions.
- A fresh RMC position enables initial true bearing and distance in nautical miles. The [great-circle calculation](https://www.movable-type.co.uk/scripts/latlong.html) uses a spherical radius of 6371 km. The Mega uses single precision. Bearing and distance are hidden near coincident or antipodal positions and at an observer pole. Use the numbers as bench estimates.
- [Waypoint VMG](https://support.garmin.com/en-IN/?faq=e5LwusViLZ95VTDwn2Alt7) is speed over ground multiplied by the cosine of the difference between course and bearing. Positive means approaching. The knob adjusts a separate display reference. This code issues no steering commands.

## Check with synthetic input

On the spare Mega use `BW_SOURCE=Listener`, `BW_USB=Sentences` and `BW_USB_VTG=1`. Leave `BW_TX3=0` and `BW_CAN=0`. Enable `BW_DISPLAY=1` only with the verified screen and pin map. Send each line with CRLF on the isolated bench. For a test build with `BW_WP_LAT=0` and `BW_WP_LON=1`, this synthetic position is one degree west of the target.

```text
$GNRMC,120000.12,A,0000.000,N,00000.000,E,10.0,090.0,010101,,,A*79
$GPGGA,120000,0000.000,N,00000.000,E,1,08,1.0,17.2,M,0.0,M,,*4C
$SDDPT,3.7,-0.5,50.0*4C
```

Expect UTC 120000, speed 10.0 kn, course and bearing 90° true, waypoint distance about 60.04 NM, VMG +10.0 kn, eight satellites, altitude 17.2 m and depth 3.7 m. With the USB option enabled, expect `$GNVTG,90.0,T,,M,10.0,N,18.5,K*4A`. Stop depth alone while repeating GPS sentences and verify depth expires. The [host tests](../tests/v05/nav_test.cpp) also cover corrupt frames, wraparound, missing fields and reversing course.
