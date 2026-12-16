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
