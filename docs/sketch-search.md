# Finding an older NMEA sketch across disks

The earlier sketch and box are still unidentified. Treat 2021 as a clue. A backup can have a newer date and an older sketch may have been reused. No board connection is needed for this search.

## Keep one private log

Copy this table to a private folder outside the repository. Give each computer, disk and backup snapshot a short label. Record paths locally. Drive letters can change.

| Source label | Snapshot / date | Folder checked | Source or binary candidates | Archives still to inspect | Skipped folders / next step |
| --- | --- | --- | --- | --- | --- |
| Disk A | | | | | |

1. Check each old user's [Arduino sketchbook](https://support.arduino.cc/hc/en-us/articles/4412950938514-Open-the-Sketchbook-folder). Typical locations are `Documents\Arduino` on Windows, `~/Documents/Arduino` on macOS and `~/Arduino` on Linux. Check redirected Documents folders, old Arduino IDE preferences and portable installations too.
2. Check old project folders, synced copies, downloads, email attachments, USB backups, archives, Git branches and history. Check `platformio.ini` with `src/main.cpp`. Search the original home folders before expanding to a large backup.
3. Look for `arduino_build_*`, `*.ino.cpp`, `*.elf`, `*.hex` and `*.eep` in saved build trees and temporary folders. Generated C++ can preserve much of the sketch. A compiled image alone cannot recover its source. See the [Arduino build process](https://docs.arduino.cc/arduino-cli/sketch-build-process/).
4. Search for several clues together. `NAVMAN`, `NavBus`, `NMEA`, `MWV`, `VWR`, `VPW`, `4800`, `SoftwareSerial` and `Serial1` are useful. A sketch may parse incoming lines without mentioning the brand. Library examples and the newer WindBridge code can also match.

## Optional local PowerShell inventory

Use a healthy local copy of one selected folder. Replace the blank path in the first line. This prints filenames and metadata only. It does not open a serial port, change files or send results anywhere. It does not inspect archive contents, Git history or offline backups. Record any access errors as gaps. Avoid recursive reads on a failing disk.

```powershell
$root = ''
if ([string]::IsNullOrWhiteSpace($root) -or !(Test-Path -LiteralPath $root -PathType Container)) {
    throw 'Choose one local project or backup directory first.'
}
$issues = @()
$candidates = Get-ChildItem -LiteralPath $root -File -Recurse -Force -ErrorAction SilentlyContinue -ErrorVariable +issues |
    Where-Object {
        $_.Extension -in '.ino','.pde','.elf','.hex','.eep','.zip','.7z','.rar' -or
        $_.Name -in 'platformio.ini','main.cpp','preferences.txt' -or
        $_.Name -like '*.ino.cpp' -or $_.Name -match 'navman|navbus|nmea|anemom|wind'
    }
$candidates | Select-Object FullName,Length,LastWriteTime
"Enumeration errors requiring follow-up = $($issues.Count)"
$issues | ForEach-Object { $_.Exception.Message }
```

For a promising local project folder, the following optional pass reads source text and lists matching filenames. Use the same checked `$root` or repeat the inventory on the narrower folder first. Reading cloud placeholders can trigger downloads. Inspect archives on a private working copy. Do not execute unknown builds.

```powershell
if ([string]::IsNullOrWhiteSpace($root) -or !(Test-Path -LiteralPath $root -PathType Container)) {
    throw 'Choose a local project directory first.'
}
Get-ChildItem -LiteralPath $root -File -Recurse -Force |
    Where-Object { $_.Extension -in '.ino','.pde','.h','.hpp','.c','.cpp','.cc' } |
    Select-String -List -Pattern 'NAVMAN|NavBus|NMEA|MWV|VWR|VPW|4800|SoftwareSerial|Serial[123]' |
    Select-Object Path,LineNumber
```

## Validate a candidate

- Preserve the entire directory, including adjacent tabs, libraries, board configuration and any build logs. Work on a copy. Use `Get-FileHash -Algorithm SHA256 -LiteralPath 'path-to-file'` on each candidate to identify identical copies. Compare the surrounding project files as well.
- Look for a receive path, its UART or software serial pins, baud, message tokens, units, checksum handling, timeout and downstream action. Separate what the code reads from what it transmits. A string match alone is weak evidence.
- Compare against photographs and a private instrument capture if available. Test a copy with the [simulator](../tools/README.md) on a disconnected bench. Keep the original board untouched and follow [firmware preservation](firmware-recovery.md).
- Keep paths, source archives, raw captures, photos, device identifiers and dumps private. A redacted list of expected sentences, baud rate and pin functions is enough to begin comparing against [WindBridge04](wiring04.md).
