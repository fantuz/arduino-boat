# Try the WindBridge05 LCD on a PC

**[Launch the simulator in your browser](https://fantuz.github.io/arduino-boat/)**. It starts in **Demo → Under sail**. Click the knob to try the four LCD pages. No download or Arduino is needed.

Select **Offline simulator** on the [live page](https://fantuz.github.io/arduino-boat/) or [download the complete offline ZIP](https://fantuz.github.io/arduino-boat/WindBridge05-offline.zip) (about 93 MB). It includes the portable Windows compiler, USB uploader and drivers, Arduino sketch, libraries, simulator, LCD screenshots, wiring guide, diagrams and PDF. [ZIP checksum](https://fantuz.github.io/arduino-boat/WindBridge05-offline.zip.sha256) · [Windows tool sources](https://fantuz.github.io/arduino-boat/Windows-sources.txt)

## Use the simulator without internet

1. Extract the **entire ZIP** to a short, writable folder. Keep all four command files, `Drivers/`, `Windows/`, `Arduino/` and all the wiring and LCD files alongside `WindBridge05-simulator.html`.
2. Open **`WindBridge05-simulator.html`** in a desktop browser. No server or installation is needed.
3. Choose **Wiring diagrams** (**Diagrams** on phones) to open any of the 12 full-size sheets or the **Wiring guide**. **Wiring PDF** opens the printable set. If your browser uses an external PDF viewer, you can also open `wiring05/windbridge05.pdf` directly.
4. Choose **LCD pages** to view all four screens. Individual 480 × 320 screenshots are in `lcd05/`.
5. Select **Arduino sketch and libraries** at the bottom of the page for the local build guide.

The extracted copy uses its own files even when you reconnect. Download a fresh ZIP for updates and match the pin map code on the sheets to the guide for the sketch you plan to use. The separate [wiring ZIP](https://fantuz.github.io/arduino-boat/WindBridge05-wiring.zip) remains available for just the diagrams and PDF.

The [standalone HTML in the repository](WindBridge05-simulator.html) and [source page](../tools/lcd05/index.html) use the online wiring links. Use the complete offline ZIP for local wiring access.

## Compile the Mega sketch offline

On a Windows 10 or 11 PC that runs 32-bit Windows applications and command scripts, **double-click `Compile.cmd`** after extraction. The kit uses Arduino CLI 1.6.0, Arduino AVR Boards 1.8.8 and AVR GCC 7.3.0 for the ATmega2560. It needs no installed IDE, internet connection, administrator privileges or connected Mega. Test once offline before departure. Other platforms can use the simulator and the editable sources.

Open `Arduino/START.html` for local instructions. In PowerShell, run either command from the folder containing `Compile.cmd`.

| Command | Build | Output |
| --- | --- | --- |
| `.\Compile.cmd sketch` | Saved sketch settings, same as double-clicking | `Build\sketch\WindBridge05.ino.hex` |
| `.\Compile.cmd listener` | Colour LCD and NMEA listener | `Build\listener\WindBridge05.ino.hex` |

The launcher keeps the tool settings, libraries and build cache in the extracted folder. You can discard the generated `Build` folder before moving the kit or to force a clean build. Only use output from a successful build. The ZIP includes the [tool source list](https://fantuz.github.io/arduino-boat/Windows-sources.txt) in `Windows/SOURCES.txt`, license texts, source archives and AVR build scripts. To check the ZIP before extraction, compare the published checksum above with `Get-FileHash .\WindBridge05-offline.zip -Algorithm SHA256`.

**Optional installed tools.** If you prefer Arduino IDE or [your own CLI](https://docs.arduino.cc/arduino-cli/commands-reference/arduino-cli_compile/), install Arduino AVR Boards 1.8.8 in that environment before going offline. For the IDE, temporarily select the extracted `Arduino` folder as the sketchbook location, restart the IDE and open `Arduino/WindBridge05/WindBridge05.ino`. Select the Mega 2560 and choose **Verify**. Alternatively, run this command inside the extracted `Arduino` folder.

~~~sh
arduino-cli compile -b arduino:avr:mega --libraries libraries WindBridge05
~~~

The ZIP contains BoatWind, the Mega's Wire and SPI sources, UTFT 2.83, NMEA2000 4.22.1, NMEA2000_mcp 1.1.2 and the matched CAN_BUS_Shield driver. The three CAN libraries are needed only for optional MCP2515 builds. Keep the provided versions together. The author distributes [UTFT 2.83](https://github.com/hexdump/UTFT/tree/8ea6174e2d67e216219c6952745047de8ebe0909) under [CC BY-NC-SA 3.0](https://creativecommons.org/licenses/by-nc-sa/3.0/) for noncommercial use. The kit includes licenses and `Arduino/SOURCES.txt` with upstream URLs and checksums.

Edit `WindBridge05/Profile.h` and `WindBridge05/Pins.h` in your working copy. Keep local changes separately before extracting an update. Local sketch edits do not rebuild the simulator or diagrams.

## Back up the Mega before uploading

Read the [recovery procedure and compatibility limits](firmware-recovery.md#offline-mega-2560-backup-and-restore) before connecting the original box. Both physical upload modes automatically save fresh flash and EEPROM copies under `%USERPROFILE%\WindBridge-Backups`. Each dated folder includes `before-upload` in its name. A failed check blocks programming. This includes unreadable or blank application flash, unsupported bootloaders and disk errors.

Use `Backup.cmd` to save just the current board. Copy the dated folder to a private disk and run `.\Restore.cmd check` to verify the copy without accessing a port. `Restore.cmd` is a separate, confirmed operation that replaces both memories after saving the current board. See **Backup and restore** in `Arduino/START.html` when offline.

## Upload to the Mega 2560 by USB

**Use a spare ATmega2560 with a working stock bootloader.** A real upload replaces the sketch. Leave the original 2021 box disconnected until you have [preserved its firmware](firmware-recovery.md). The port list includes other serial devices such as NMEA adapters.

| In PowerShell at the ZIP root | Action |
| --- | --- |
| `.\Upload.cmd test` | Rebuild the saved sketch and verify a virtual upload without opening a port |
| `.\Upload.cmd test listener` | Same rehearsal with the colour LCD and NMEA listener |
| `.\Upload.cmd` | Rebuild and check the saved sketch, confirm the port, verify a new backup and upload |
| `.\Upload.cmd listener` | Same automatic backup and upload for the LCD and NMEA listener |

1. With power off, disconnect shields, the boat supply, external loads and buses. Leave RX0/TX0 free. Use USB power alone and a USB data cable on the bench.
2. Open Device Manager → **Ports (COM & LPT)**. Compare the list before and after connecting the spare Mega. Close serial monitors and release browser serial connections.
3. Double-click **Upload.cmd** or use the appropriate command above. Enter the identified port, for example `COM7`, then type `UPLOAD COM7` to authorize backup, upload and one automatic restore if programming or verification fails. Press Enter without typing to cancel.
4. Keep USB connected until the command finishes. **Backup verified** starts programming automatically. **Upload verified on the Mega 2560** confirms the new image. Check operation on the bench before connecting any field equipment.
5. Open [`operation.log`](firmware-recovery.md#read-the-operation-log) in the printed backup folder with Notepad. It includes the port, profile, UTC times, hashes, verification results and any recovery attempt. Save the whole folder privately.

If writing starts and the upload fails, both profiles use the verified backup from that attempt to restore the previous firmware and EEPROM on the same USB connection. **Exit 3** means the previous contents were verified. **Exit 4** means recovery is unconfirmed. Keep the board isolated and follow the [recovery guide](firmware-recovery.md#automatic-recovery-after-a-failed-upload) before any further writes.

The [launcher](../tools/lcd05/Upload.cmd) uses AVRDUDE 8.0-arduino.1 on a virtual Mega to compare the compiled HEX and binary. The [Windows recovery utility](../tools/lcd05/recovery/Mega.cs) keeps one USB connection at 115200 baud for backup, upload and verification. Normal uploads write only application pages below `0x3C000` and verify flash and unchanged EEPROM. Recovery can write changed EEPROM blocks. Neither operation writes the bootloader, fuses or lock bits. The virtual test cannot check a cable, driver or bootloader.

The portable AVR compiler accepts an extracted path up to 100 characters using ASCII letters, digits, spaces, underscore, hyphen and period. Move the whole kit to `C:\WindBridge05` if the launcher rejects its current folder. This check runs before the compiler and before any USB access.

### If Windows does not show a COM port

Keep an existing working driver. Windows includes [USB serial support](https://learn.microsoft.com/en-us/windows-hardware/drivers/usbcon/usb-driver-installation-based-on-compatible-ids). If a data cable and a different USB port do not help, look under **Device Manager → device properties → Details → Hardware Ids**.

| Confirmed USB interface | Offline action |
| --- | --- |
| Arduino or Genuino `VID_2341`, PID `0042`, `0010` or `0242` | Choose **Update driver → Browse my computer for drivers** and point Windows to `Drivers\Arduino`. The [Arduino AVR Boards files](https://github.com/arduino/ArduinoCore-avr/tree/1.8.8/drivers) pair signed catalogs with the INF files that select Windows' own serial driver. |
| [WCH CH340/CH341](https://www.wch-ic.com/downloads/ch341ser_exe.html), commonly `1A86:7523` | For a matching device only, run `Drivers\WCH\CH341SER.EXE` (v4.0, Nanjing Qinheng Microelectronics) and select **Install**. Reconnect and recheck the port. Some [CH340 batches require an older driver](https://support.arduino.cc/hc/en-us/articles/13148652511260-avrdude-ser-open-can-t-set-com-state-for-COMn). |
| Other interfaces, including older `2A03`, FTDI and CP210x | Take the matching vendor package along separately. A working PC may also let you [export a specific vendor driver](https://learn.microsoft.com/en-us/windows-hardware/drivers/devtest/pnputil-command-syntax#export-driver) for your own use. |

Neither command installs drivers. Installation can require administrator approval. Managed computers may block USB devices, scripts or older driver packages. Never force a mismatched driver or disable signature checks. Test with the intended PC and spare board offline before departure.

![The four 480 × 320 display pages with a 016 degree reference](lcd05.png)

[Wind](lcd05/wind.png) · [Navigation](lcd05/navigation.png) · [Motion](lcd05/motion.png) · [Diagnostics](lcd05/diagnostics.png)

## A first trip through the controls

1. On **Wind**, select **Across the bow** and watch 359° become 0° and then 1°. Turn the knob using the mouse wheel or drag its rim. Drag up or down near its centre for small adjustments.
2. Click the knob to open **Navigation**. Compare the reference with the GPS course. A reference of 016° and a course of 358° give a difference of +18°. Turning the knob only changes this local reference.
3. On **Motion**, switch simulated motion off. The inclination and heading clear while GPS altitude and satellite count remain available. Switch motion on again and allow a few seconds for the next probe.
4. On **Diagnostics**, watch the wind sequence and the motion fault count. The RX3 listener has no local wind sensor pairs, so GOOD PAIRS and SENSOR FAULTS stay at zero. LOOP MAX reflects the virtual clock.
5. Choose **Signal loss** and return to Wind. Every 30 seconds the demo interrupts depth, relative wind, then GPS track. The sketch expires readings independently. Turn off a single feed at any time for a longer test.

| Control | Action |
| --- | --- |
| Knob click or N | Next LCD page |
| 1, 2, 3, 4 | Jump directly to a page |
| Left / right arrows, mouse wheel over knob or − / + | Change the reference by 1°. Shift with arrows or wheel gives 10° |
| P or Pause | Freeze demo or replay time and inspect any page |
| Hold | Freeze just the selected monitor. The instrument continues running |
| Reset | Restart the current source and clear the reference |

Keyboard shortcuts yield to the text editor and input controls. Click the background to return to the shortcuts. Changing input or scenario resets the simulated clock and measurements while retaining the current page and reference.

## Receive NMEA 0183

**Replay** accepts pasted text or a local log up to 2 MiB. Try **Run replay** with the preloaded sample, then replace it with your sentences, one per line. This small example should display 65.5° relative wind, 7.2 knots and 3.7 m depth.

~~~text
$WIMWV,65.5,R,7.2,N,A*10
$SDDPT,3.7,-0.5,50.0*4C
~~~

The player ignores text before the first dollar sign on each line, restores CRLF and replays at 4800 baud, 8N1. Original capture timestamps are ignored. Short loops repeat at most once per second. **Add missing checksums** helps when typing by hand. Existing checksums are always validated. With Loop off, the clock keeps running after the last line, so wind clears at 1.5 seconds and navigation data at 3 seconds.

The RX3 monitor shows the four latest sentences and how the sketch treated them. Relative MWV supplies wind. RMC supplies UTC, speed and course. GGA supplies altitude and satellites. DPT and DBT supply depth below the transducer. A true-wind MWV or an unrelated sentence is ignored. A valid relative MWV with status V clears an existing wind reading immediately. A bad checksum cannot refresh a previous reading. **USB diagnostics** shows the sketch's rotating once-per-second reports.

**Serial** is optional. Use a desktop browser with Web Serial, such as Edge or Chrome, and a separate receive-only NMEA 0183 interface. Click **Choose port** to select it. The adapter must provide raw 4800 8N1 sentences with checksums and CRLF. The serial reader has no transmit path. Keep the window in the foreground, then disconnect when done. This simulator does not set up or test vessel wiring. The Mega's 115200 USB diagnostics are a different data format.

The browser processes logs locally. The simulator makes no automatic network requests after loading and does not save or upload logs. The ZIP's guide and drawings work offline. External references in the PDF require internet access. Raw NMEA can contain your location. Check the RX3 monitor before sharing a screenshot.

## What runs on the PC

The compiled [WindBridge05 sketch](../examples/WindBridge05/WindBridge05.ino) runs with the Listener source, the panel enabled and USB diagnostics selected. WebAssembly runs setup, loop, the NMEA parsers, encoder transitions, motion estimation and display formatter. The browser supplies a 1 ms clock, virtual LSM9DS1 registers and a 480 × 320 canvas. Presses supply debounced switch states and direct interactions repaint the page even while paused. The original bitmap typeface is approximated with 16 × 16 cells. The case and knob are illustrative.

Under sail and Across the bow use a fictional route and waypoint. Replay and Serial supply no waypoint or IMU. In those modes blank motion readings and rising IMU fault counts are expected. The input is the listener profile, so wind comes from MWV. There is no simulated Modbus or analog sensor acquisition, steering, CAN output, electronics validation or measurement of real Mega timing.

## Automatic publishing

Push changes to `feature/windbridge-v0.5` to refresh the [live simulator](https://fantuz.github.io/arduino-boat/). The [Pages workflow](../.github/workflows/windbridge05-pages.yml) runs for changes to the v0.5 sketch and headers, shared library, simulator, wiring generators and template, build dependencies, tests and the workflow itself. Pushes to other branches, including v0.4, do not trigger it.

GitHub Actions compiles the sketch in the Listener configuration, tests the WebAssembly firmware, NMEA inputs and simulated serial adapter, then runs the packaged page in Chrome. The browser pauses the synthetic sailing demo at a fixed instant with a 016° reference and captures the four displays. Pages publishes the simulator together with the [combined preview](https://fantuz.github.io/arduino-boat/lcd05.png) and individual screenshots. A failed build or test leaves the previous download and site online.

The same run tests the sketch on a virtual Mega, reads the [pin assignments](../examples/WindBridge05/Pins.h) and generates the [wiring guide](wiring05.md#updating-the-wiring), 12 diagrams and printable PDF. The [offline packager](../tools/lcd05/offline.py) keeps the tested simulator code, replaces the download controls with local links and adds the generated wiring and screenshots. Before publishing, the workflow extracts the ZIP, compares its images and PDF with the site files and [tests the extracted simulator in Chrome with networking disabled](../tests/v05/offline.test.js).

After deployment, a separate job updates the standalone HTML, `tools/lcd05/firmware.js`, `docs/lcd05.png`, the four PNGs in `docs/lcd05/`, `docs/wiring05.md` and the drawings in `docs/wiring05/` on the v0.5 branch. Only this job has repository write permission. It skips unchanged files and superseded builds. The generated files do not trigger another build. Pull the latest v0.5 branch before your next edit to include the automatic commit.

Check [workflow runs on the v0.5 branch](https://github.com/fantuz/arduino-boat/actions?query=branch%3Afeature%2Fwindbridge-v0.5) for status. Both HTML files carry the source commit ID in a `windbridge-revision` meta tag. The later snapshot commit refers to that same ID. Refresh an open tab or download the ZIP again to get the new version. The old `gh-pages` branch remains a static fallback.

For intentional changes to screen labels, controls or sample readings, update the matching expectations in [the LCD test](../tests/v05/lcd.test.js) and [the browser test](../tests/v05/browser.test.js).

## Offline build and tests

The checked-in HTML and `firmware.js` are offline snapshots. The hosted build recompiles from source on every matching push. To package the local simulator with its existing firmware, run this command from the repository root with Python 3.

~~~sh
python tools/lcd05/build.py
~~~

The result is `build/lcd05/WindBridge05-simulator.html`. To refresh both offline snapshots after changing C++ sources, use the full Zig 0.14.1 distribution, including its runtime licenses. Publishing to Pages requires no local build.

~~~sh
python tools/lcd05/build.py --zig zig --out docs/WindBridge05-simulator.html
node tests/v05/feeds.test.js
node tests/v05/lcd.test.js
node tests/v05/serial.test.js
~~~

The Node checks use built-in modules. The optional browser test needs Playwright with Chromium. Set `LCD_BROWSER` to a local Edge or Chromium executable to use that installation. The test injects a virtual port before loading the page. Set `LCD_PREVIEW` to a PNG destination such as `build/lcd05.png` to capture the sheet and write the individual pages to the adjacent `build/lcd05/` directory.

~~~sh
node tests/v05/browser.test.js
node tests/v05/browser.test.js docs/WindBridge05-simulator.html
~~~

To package the snapshots in `docs/` and the matching checked-out sources, use Python 3.9 or newer with the Windows .NET Framework compiler or Mono `mcs` and `mono` on other platforms. The first packaging run uses `--fetch` to obtain pinned [libraries](../tools/lcd05/arduino_kit.py) and [Windows tool archives](../tools/lcd05/windows_kit.py). Later runs can omit it to reuse the verified `build/arduino-kit/` cache without a connection. End users can just extract the published ZIP.

~~~sh
python -m pip install -r docs/wiring05-requirements.txt
python tools/lcd05/offline.py --fetch
python -B tests/v05/recovery.py
python -m zipfile -e build/lcd05/WindBridge05-offline.zip build/lcd05/extracted
node tests/v05/offline.test.js build/lcd05/extracted/WindBridge05-simulator.html
python -B tests/v05/compile.py --kit build/lcd05/extracted/Arduino
~~~

The Linux job installs the Mega toolchain on the runner before isolating the compiler from the network. It compares the extracted sources with the repository, uses an empty user sketchbook and checks all seven library paths in the combined build. It compiles 12 configurations and checks nine invalid configurations. A [Windows test](../tests/v05/portable.ps1) extracts the Pages ZIP in a fresh path containing spaces. It checks driver signatures, runs both builds with download proxies blocked, checks local compiler and library paths and verifies both HEX files on virtual Megas. A deliberate compilation failure must prevent reuse of an old HEX. Deployment waits for both jobs. The tests do not install drivers or program hardware.

See also [the panel build guide](windbridge05.md), [navigation details](nav05.md) and [motion and controls](motion05.md).
