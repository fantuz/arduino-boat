# Preserving an older Arduino NMEA box

**The original board has yet to be identified. Leave it unpowered if found off.** If it is running and the live state matters, avoid resetting, disconnecting or opening a serial port. Even [starting Serial Monitor can reset an Uno or Mega](https://support.arduino.cc/hc/en-us/articles/4839084114460-If-your-board-runs-the-sketch-twice). A reset restarts the sketch, which may change settings or drive outputs.

## What can be recovered

For multiple development machines or backup disks, use the [private search log and optional PowerShell checks](sketch-search.md). The original source and board are still unidentified.

Search the original development computer and backups first. Check Arduino sketchbooks, archives, version history and old build folders for `.ino`, `.pde`, `.h`, `.cpp`, `.elf` and `.hex` files. Look for the original library versions and board settings. Preserve these files unchanged. An ELF may still contain symbols.

| Memory | What to expect |
| --- | --- |
| Flash | Compiled instructions, constants and sometimes readable NMEA strings. [Arduino uploads program bytes](https://docs.arduino.cc/arduino-cli/sketch-build-process/). Reading them cannot reconstruct the original source or comments. |
| EEPROM | Settings or calibration if the sketch saved them. Back up separately. |
| SRAM | Temporary variables and buffers. Power loss discards them. A bootloader read cannot preserve the running state. |

See the [Arduino memory guide](https://docs.arduino.cc/learn/programming/memory-guide/). Keep dumps, logs and photos private. They can contain identifiers, credentials or position data.

## Before any connection

1. Photograph both sides, board revision, processor markings, shields, connectors, jumpers and cable orientation before changing anything. Identify the main processor separately from the USB interface chip.
2. Confirm the board model, logic voltage, supply polarity, power paths and bootloader from records and markings. Stop if any are uncertain. Do not upload a test sketch or burn a bootloader.
3. Proceed only on your own or an explicitly authorized board, once loss of live state is acceptable. With power off, isolate the bare board from vessel power, NMEA, RS-485, shields and all loads. For the confirmed stock boards below, use USB alone on the bench. Close other serial applications and identify the correct COM port in Windows Device Manager.

## Offline Mega 2560 backup and restore

The [v0.5 offline ZIP](https://fantuz.github.io/arduino-boat/WindBridge05-offline.zip) includes a Windows utility for **an identified ATmega2560 with the stock Arduino Mega bootloader**. Read the isolation steps above before connecting. Use a spare board for initial trials.

### Automatic backup before upload

Both `Upload.cmd` and `Upload.cmd listener` require a fresh backup. After the build and virtual check, confirm the board once with `UPLOAD COM7`, substituting the actual port. The tool keeps the same USB connection open from backup through programming and read-back. Opening the port can reset the board.

The tool creates a unique dated `before-upload` folder under `%USERPROFILE%\WindBridge-Backups`. It reads flash and EEPROM twice, compares the results, checks bootloader compatibility and flushes the files to disk. It then reopens the files and verifies the sizes, SHA-256 checksums and contents against the original capture. A successful check starts programming automatically. A failure stops the upload before any flash or EEPROM write. Older backups never satisfy this requirement.

After programming, the tool verifies the complete flash and confirms that EEPROM still matches the backup before allowing the sketch to start. **Backup verified** means the original data was saved. Keep USB connected until the command finishes, including any recovery.

Uniform application flash, including an entirely blank application, cannot pass the existing recovery checks. An erased EEPROM is allowed. If the tool cannot create or verify the backup, check available storage, permissions, cable and board compatibility. Do not use a different uploader to bypass the failure. The virtual `Upload.cmd test` modes never open a port or make a board backup.

### Read the operation log

After you confirm the port, the utility prints the path to `operation.log`. Open it with Notepad in the new dated folder under `%USERPROFILE%\WindBridge-Backups`. A real upload uses the same `before-upload` log from the first connection attempt through any automatic recovery. Standalone `Backup.cmd` and manual `Restore.cmd` write to their own new `original` and `before-restore` folders, leaving earlier records untouched.

Each line starts with the UTC time and milliseconds since the operation began. The log includes the COM port, upload profile, application size and SHA-256, processor signature, fuse and lock readings, both backup passes, file hashes, page counts and flash and EEPROM checks. After a failure, look for the error, the byte address when available and the recovery steps that follow it. The restart reply is recorded separately from memory verification.

Read the last line first. `END exit=0` indicates success. See the [upload result codes](#automatic-recovery-after-a-failed-upload) below for other outcomes. A missing `END` means the record is incomplete. Check the console and keep the board isolated if its state is uncertain.

The utility checks that the log can be saved before opening USB and again after the backup. A failure at either point blocks programming. Once writing begins, logging runs independently so a disk error cannot trigger or prevent a restore. If the console warns about an incomplete log, save the console messages. Losing the backup files themselves can still prevent recovery.

Keep the log private. It records hashes and diagnostic details without copying raw firmware or settings into the text. The manifest verifies the two binary files independently. Older backups without logs remain usable. Virtual tests, cancelled prompts, compilation failures and `Restore.cmd check` create no backup folders or logs.

### Automatic recovery after a failed upload

Confirming `UPLOAD COM7` also authorizes **one automatic restore** if a flash write was attempted and programming or read-back fails. A missing reply can mean a page was already written. Both upload profiles use the same safeguards. A cancelled operation, failed backup or virtual test never starts recovery.

1. The utility reopens this attempt’s `before-upload` files and compares both memories, the fuse and the lock byte with the verified copy held in memory. It never chooses another folder.
2. It keeps the original USB connection open, checks the processor and stock bootloader again and compares two full reads. Flash outside the attempted pages must still match. The loader has a separate erase counter, so the utility also checks that a reset actually returned the read address to zero before writing.
3. It restores the original application pages and verifies all flash, then repairs changed EEPROM blocks. A final independent read must match every saved flash and EEPROM byte. Allow several minutes and keep the board isolated.

| Exit code | What to do |
| --- | --- |
| 0 | The selected upload or virtual test passed. Check the physical board on the bench before reconnecting it. |
| 1 or 2 | Check the reported error, cancellation or command usage. Resolve the cause before starting again. |
| 3 | **Previous firmware and EEPROM restored and verified.** The upload failed. This confirms memory contents only. Keep the backup and check that the old sketch starts on the bench. |
| 4 | **Automatic restore unconfirmed.** Leave the board isolated. Preserve the printed folder and follow the manual checks below. |
| 5 | The new image passed verification but the restart reply was lost. Check the board on the bench. A missing reply at this stage does not trigger another write. |

A power cut, disconnected cable, stopped process, damaged backup or failed reset can leave the board partly programmed. The utility never reconnects automatically or retries the upload. Check the printed folder with `.\Restore.cmd check` on the PC. Only after confirming the physical board, resolving the fault and verifying the files should you consider `Restore.cmd`. Manual restore requires a readable, nonuniform application on the target so it can save its own backup. If the application is blank or any check fails, keep the board and files intact for qualified recovery.

### Separate backup and restore

For the original box, use the standalone backup first if you want a second private copy before committing to an upload.

Extract the entire ZIP. Open `Arduino/START.html` for the offline instructions. The command files run the included .NET Framework 4.x program, built from [the serial protocol](../tools/lcd05/recovery/Mega.cs) and [the backup and restore utility](../tools/lcd05/recovery/Recovery.cs). They require no network, installed Arduino tools or cloud storage.

1. **Save.** Close other serial applications. Double-click `Backup.cmd`, select the identified Mega port and type `BACKUP COM7` using the correct port. A blank answer cancels. The tool opens USB once, checks the processor response and reads all flash and EEPROM twice. It requests no memory writes. The reset can restart the original sketch and its startup code can change settings.
2. **Preserve.** Wait for **Backup verified**. In File Explorer open `%USERPROFILE%\WindBridge-Backups`. Copy the entire dated folder to a second private disk. Record the physical board, port and UTC time. The folder contains the compiled program and potentially sensitive settings. Never commit these files.
3. **Check without USB.** Open PowerShell in the kit folder. Run `.\Restore.cmd check` and paste the copied folder path. This checks the format, exact sizes, SHA-256 hashes and bootloader compatibility. If anything fails, keep the files and stop before uploading. A folder without a valid manifest is incomplete. A matching checksum detects changes but cannot authenticate a backup from another person.
4. **Restore only when needed.** Double-click `Restore.cmd`. Select the original folder by number or full path. Check the selected folder and hashes. Independently confirm the physical board and port. Type `RESTORE COM7` with the actual port. This replaces both the program and the settings. It first creates a separate verified `before-restore` backup of the target. It verifies the entire flash before writing changed EEPROM blocks and then checks the entire EEPROM. Keep power steady until **Restore verified** appears. Test on the bench. An interrupted write requires investigation and may leave the board unable to start.

| File | Contents |
| --- | --- |
| `flash.bin` | 262,144 bytes, including the 8,192-byte bootloader for comparison |
| `eeprom.bin` | All 4,096 bytes, including unused or erased space |
| `manifest.txt` | Format, ATmega2560 signature, high fuse, lock byte and SHA-256 checksums |
| `operation.log` | Timestamped operation history and final result, separate from the verified binary files |

### USB recovery limits

- This utility cannot identify an individual board by its COM number or processor signature. It cannot preserve SRAM, source code, the separate USB interface processor or a running session.
- The stock bootloader [doubles the supplied address for EEPROM reads](https://github.com/arduino/ArduinoCore-avr/issues/23). Ordinary page reads can silently skip data. The first pass streams from zero. The second pass reloads each block at half its byte offset. Both results must match. The EEPROM write handler uses byte offsets. An all-erased EEPROM can be legitimate.
- The restore check requires the exact erased-byte-padded [Arduino AVR Boards 1.8.8 Mega bootloader image](https://github.com/arduino/ArduinoCore-avr/blob/1.8.8/bootloaders/stk500v2/stk500boot_v2_mega2560.hex), high fuse `D8` and the stock low six lock bits `0F`. A readable but unfamiliar image can leave raw files for diagnosis. Do not rely on them for recovery. Some older loaders ignore EEPROM writes. If unsupported, keep the board intact and arrange a qualified read-only ISP backup.
- The [stock erase counter](https://github.com/arduino/ArduinoCore-avr/blob/1.8.8/bootloaders/stk500v2/stk500boot.c#L974-L1074) advances from zero independently of the write address and stops at `0x3C000`. Restore writes complete 256-byte pages from zero through the last difference below that limit. It refuses any difference in `0x3C000–0x3DFFF` or the bootloader at `0x3E000–0x3FFFF`. It never issues chip erase, bootloader, fuse or lock writes.
- The [recovery tests](../tests/v05/RecoveryTests.cs) use a [simulated bootloader](../tests/v05/SimulatedMega.cs). They cover lost replies, changed settings, flash and EEPROM verification errors, a missing reset, a disconnected board and damaged or substituted backups. The physical serial link, power supply and original hardware still require a bench test.

## Optional flash backup for two stock boards only

Use this example **only** for a classic 5 V [Uno R3 with ATmega328P](https://docs.arduino.cc/hardware/uno-rev3/) or [Mega 2560 Rev3 with ATmega2560](https://docs.arduino.cc/hardware/mega-2560/) with its stock bootloader. Other boards, modified bootloaders and unknown clones require their own procedure.

Use [AVRDUDE 8.x](https://avrdudes.github.io/avrdude/8.0/avrdude_4.html) on the path with its matching configuration. In Windows PowerShell, start in a private local backup folder outside the repository. Set both blank values after the checks above. The [115200 baud setting](https://github.com/arduino/ArduinoCore-avr/blob/master/boards.txt) is for the USB bootloader. Each pass can reset the board.

```powershell
& {
    $board = ''  # UnoR3 or Mega2560R3
    $port = ''   # Confirmed port, for example COM7

    switch ($board) {
        'UnoR3' {
            $part = 'm328p'
            $protocol = 'arduino'
            $size = 32768
        }
        'Mega2560R3' {
            $part = 'm2560'
            $protocol = 'wiring'
            $size = 262144
        }
        default { throw 'Stop until the board is confirmed.' }
    }
    if ($port -notmatch '^COM[1-9][0-9]*$') { throw 'Confirm the COM port.' }

    $ErrorActionPreference = 'Stop'
    $tool = (Get-Command avrdude.exe -CommandType Application).Source
    $folder = New-Item -ItemType Directory -Path ("flash-" + [guid]::NewGuid())
    $folder.FullName
    Push-Location -LiteralPath $folder.FullName
    try {
        $hashes = foreach ($pass in 1, 2) {
            $file = "read-$pass.bin"
            if (Test-Path -LiteralPath $file) { throw 'File already exists.' }
            & $tool -p $part -c $protocol -P $port -b 115200 -n -A -U "flash:r:${file}:r" | Out-Host
            if ($LASTEXITCODE -ne 0) { throw 'Read failed. Preserve partial files.' }
            if ((Get-Item -LiteralPath $file).Length -ne $size) { throw 'Unexpected length.' }
            $bytes = [IO.File]::ReadAllBytes((Resolve-Path -LiteralPath $file).Path)
            $uniform = $true
            foreach ($b in $bytes) {
                if ($b -ne $bytes[0]) {
                    $uniform = $false
                    break
                }
            }
            if ($uniform) { throw 'Uniform data. Check the read path before continuing.' }
            Get-FileHash -Algorithm SHA256 -LiteralPath $file
        }
        $hashes | Format-List Path, Hash
        if ($hashes[0].Hash -ne $hashes[1].Hash) { throw 'Reads differ.' }
    } finally {
        Pop-Location
    }
}
```

[AVRDUDE options](https://avrdudes.github.io/avrdude/8.3/avrdude_4.html) specify a raw flash read. `-A` retains trailing erased bytes. `-n` disables device writes for `-U` operations only. Avoid terminal mode. Stop on warnings, unexpected signatures, uniform data or mismatched reads. Matching hashes show repeatability only. Record both hashes, board details and tool version alongside the backups.

## EEPROM and protected memory

[Stock Uno Optiboot](https://github.com/arduino/ArduinoCore-avr/blob/master/bootloaders/optiboot/optiboot.c#L423-L440) reads only flash. [Some Mega bootloaders misread EEPROM](https://github.com/arduino/ArduinoCore-avr/pull/24). A qualified operator can use a compatible in-system programmer (ISP) in read-only mode on the main processor to capture accessible flash and EEPROM separately. ISP also resets the target. Confirm the header, voltage and single power source before considering it.

If protection blocks reading, stop. [Microchip documents that clearing lock bits requires chip erase](https://onlinedocs.microchip.com/oxy/GUID-EEA42155-A873-46B4-9500-D88617041B0B-en-US-2/GUID-DA9954DA-96B2-46E2-8835-576161B2280B.html). Never erase, unlock, force a signature or change fuses during preservation.

If source remains missing, follow the [integration plan](integration.md) to capture isolated output and compare sentence types, units, validity flags and timing with the simulator. Treat any strings found in a backup as clues until confirmed on the wire.
