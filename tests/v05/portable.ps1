# Exercise the published launchers in a fresh Windows extraction, without a board.
param([Parameter(Mandatory, Position=0)][string]$Archive)
$ErrorActionPreference = 'Stop'
$temp = if ($env:RUNNER_TEMP) { $env:RUNNER_TEMP } else { [IO.Path]::GetTempPath() }
$root = Join-Path $temp ("WB05 " + [IO.Path]::GetRandomFileName())
[IO.Compression.ZipFile]::ExtractToDirectory((Resolve-Path -LiteralPath $Archive).Path, $root)
if (Test-Path -LiteralPath "$root\Build") { throw 'Unexpected prebuilt files in ZIP' }

# Verify the packaged driver signatures without starting an installer.
$signatures = @{
    'Arduino\arduino.cat' = 'Arduino'
    'Arduino\genuino.cat' = 'Arduino'
    'WCH\CH341SER.EXE' = 'Nanjing Qinheng Microelectronics'
}
foreach ($name in $signatures.Keys) {
    $signature = Get-AuthenticodeSignature -LiteralPath "$root\Drivers\$name"
    if ($signature.Status -ne 'Valid' -or $signature.SignerCertificate.Subject -notlike "*$($signatures[$name])*") {
        throw "Unexpected driver signature for $name ($($signature.Status))"
    }
}
$signTool = Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\bin\*\x64\signtool.exe" -ErrorAction SilentlyContinue |
    Sort-Object FullName -Descending | Select-Object -First 1
foreach ($board in 'arduino','genuino') {
    $driver = "$root\Drivers\Arduino\$board"
    if (!(Test-Path -LiteralPath "$driver.inf")) { throw "Missing $board INF" }
    if ($signTool) {
        & $signTool.FullName verify /pa /c "$driver.cat" "$driver.inf"
        if ($LASTEXITCODE) { throw "$board INF does not match its signed catalog" }
    }
}
Write-Host 'Verified Arduino and Genuino catalogs and WCH installer signatures.'

# Launch the actual packaged .NET binary on Windows. Only use file-check
# mode, which must reject an incomplete backup before looking for hardware.
foreach ($file in 'Backup.cmd','Restore.cmd','Windows\Recovery\MegaRecovery.exe') {
    if (!(Test-Path -LiteralPath "$root\$file")) { throw "Missing recovery tool: $file" }
}
$invalid = New-Item -ItemType Directory -Path "$root\Invalid backup"
Set-Content -LiteralPath "$invalid\manifest.txt" -Value 'Invalid'
$log = $invalid.FullName | & "$root\Restore.cmd" check 2>&1
if ($LASTEXITCODE -ne 1 -or !($log -match 'Invalid backup header') -or $log -match 'All serial ports') {
    throw "Unexpected recovery check result: $log"
}
Write-Host 'Packaged backup checker refused an incomplete backup without a serial connection.'
# Exercise the full manifest parser, binary reads and hashing on the Windows
# runtime too. Correct checksums cannot turn an unknown loader into a stock one.
$manifest = @('WindBridge-Mega-backup-v1 ATmega2560 1E9801', 'HighFuse D8 Lock CF')
foreach ($name in 'flash.bin','eeprom.bin') {
    $length = if ($name -eq 'flash.bin') { 262144 } else { 4096 }
    [IO.File]::WriteAllBytes("$invalid\$name", [byte[]]::new($length))
    $digest = (Get-FileHash -LiteralPath "$invalid\$name").Hash.ToLowerInvariant()
    $manifest += "$digest  $name"
}
Set-Content -LiteralPath "$invalid\manifest.txt" -Value $manifest -Encoding ascii
$log = ('"' + $invalid.FullName + '"') | & "$root\Restore.cmd" check 2>&1
if ($LASTEXITCODE -ne 1 -or !($log -match 'Unrecognized bootloader') -or $log -match 'All serial ports') {
    throw "Unexpected bootloader check result: $log"
}
Write-Host 'Windows recovery check validated the hashes and refused a nonstock bootloader.'

# Fail clearly before invoking AVR-GCC from paths its specs and plug-ins cannot
# parse reliably. The normal test root above contains a supported space.
$badParent = New-Item -ItemType Directory -Path (Join-Path $temp ("unsupported-paths-" + [Guid]::NewGuid().ToString('N')))
$badLeaves = @('WB05!bad','WB05%bad','WB05&bad','WB05-café',('W' * 110))
foreach ($leaf in $badLeaves) {
    $badRoot = New-Item -ItemType Directory -Path (Join-Path $badParent.FullName $leaf)
    Copy-Item -LiteralPath "$root\Compile.cmd" -Destination $badRoot.FullName
    $log = & "$($badRoot.FullName)\Compile.cmd" sketch 2>&1
    if ($LASTEXITCODE -ne 1 -or !($log -match 'Unsupported kit folder path') -or
        $log -match 'arduino-cli|Extract the complete ZIP') {
        throw "Unsupported path did not stop before compilation: $($badRoot.FullName) $log"
    }
}
Write-Host 'Portable compiler rejected unsupported Windows paths before starting AVR-GCC.'

$saved = @{}
try {
    foreach ($name in 'HTTP_PROXY','HTTPS_PROXY','ARDUINO_NETWORK_PROXY','NO_PROXY') {
        $saved[$name] = [Environment]::GetEnvironmentVariable($name)
        $value = if ($name -eq 'NO_PROXY') { '' } else { 'http://127.0.0.1:1' }
        [Environment]::SetEnvironmentVariable($name, $value)
    }
    $hashes = @{}
    foreach ($mode in 'sketch','listener') {
        $log = & "$root\Compile.cmd" $mode 2>&1
        $status = $LASTEXITCODE
        $log | ForEach-Object { Write-Host $_ }
        if ($status -ne 0 -or $log -match 'download(ing)?\b|https?://|error initializing instance') {
            throw "Portable $mode build failed or attempted a download"
        }
        $work = "$root\Build\work-$mode"
        $options = Get-Content -LiteralPath "$work\build.options.json" -Raw | ConvertFrom-Json
        if ($options.sketchLocation -ne "$root\Arduino\WindBridge05") { throw 'Unexpected sketch path' }
        foreach ($dir in ($options.hardwareFolders + ',' + $options.otherLibrariesFolders).Split(',')) {
            if (-not $dir.StartsWith("$root\", [StringComparison]::OrdinalIgnoreCase)) {
                throw "Build used an external hardware or library directory: $dir"
            }
        }
        $commands = Get-Content -LiteralPath "$work\compile_commands.json" -Raw | ConvertFrom-Json
        foreach ($command in $commands) {
            if (-not $command.arguments[0].StartsWith("$root\Windows\", [StringComparison]::OrdinalIgnoreCase)) {
                throw "Unexpected compiler: $($command.arguments[0])"
            }
        }
        $hex = "$root\Build\$mode\WindBridge05.ino.hex"
        if ((Get-Item -LiteralPath $hex).Length -lt 12 -or (Get-Content -LiteralPath $hex -Tail 1) -ne ':00000001FF') {
            throw "Empty or incomplete $mode HEX"
        }
        $hashes[$mode] = (Get-FileHash -LiteralPath $hex -Algorithm SHA256).Hash
    }
    if ($hashes.sketch -eq $hashes.listener) { throw 'Sketch and listener produced identical HEX files' }
    Write-Host 'Both portable Mega builds produced distinct HEX files using the extracted tools.'

    # Test mode must never select a COM port. Read back both virtual flash images.
    foreach ($mode in 'sketch','listener') {
        $log = & "$root\Upload.cmd" test $mode 2>&1
        $status = $LASTEXITCODE
        $log | ForEach-Object { Write-Host $_ }
        if ($status -ne 0 -or $log -match 'REAL UPLOAD|All serial ports|Private backup:|Reading full flash' -or
            !($log -match '[1-9][0-9]+ bytes of flash verified') -or
            !($log -match "Validated $mode application: [1-9][0-9]+ bytes") -or
            !($log -match 'Virtual upload verified')) {
            throw "Virtual $mode upload failed"
        }
        $raw = "$root\Build\$mode\WindBridge05.ino.bin"
        $length = (Get-Item -LiteralPath $raw).Length
        if ($length -gt 0x3c000 -or @($log -match "$length bytes of flash verified").Count -ne 2) {
            throw "Sketch HEX and binary were not both verified for $mode"
        }
        $hex = "$root\Build\$mode\WindBridge05.ino.hex"
        if ((Get-FileHash -LiteralPath $hex).Hash -ne $hashes[$mode]) {
            throw "Upload changed the $mode firmware"
        }
    }
    # A stale successful HEX must never get past a subsequent compiler failure.
    Add-Content -LiteralPath "$root\Arduino\WindBridge05\WindBridge05.ino" -Value "`n#error test_failed_rebuild"
    $log = & "$root\Upload.cmd" test 2>&1
    if (!$LASTEXITCODE -or !($log -match 'test_failed_rebuild') -or
        $log -match 'Virtual Mega|REAL UPLOAD|bytes of flash verified') {
        throw 'Failed rebuild did not prevent upload'
    }
    Write-Host 'Failed rebuild prevented upload of a stale HEX.'

    # Exercise the real batch result routing with an inert .NET replacement.
    # It cannot enumerate or open a serial port.
    $mockSource = @'
using System;
internal static class MockRecovery {
    public static int Main() {
        int code;
        if (!Int32.TryParse(Environment.GetEnvironmentVariable("WB_MOCK_EXIT"), out code)) return 99;
        Console.WriteLine("MOCK RECOVERY EXIT " + code);
        return code;
    }
}
'@
    $mockCs = "$root\MockRecovery.cs"
    $mockExe = "$root\MockRecovery.exe"
    Set-Content -LiteralPath $mockCs -Value $mockSource -Encoding ascii
    $csc = "$env:WINDIR\Microsoft.NET\Framework\v4.0.30319\csc.exe"
    & $csc /nologo /warnaserror+ /checked+ /target:exe "/out:$mockExe" $mockCs
    if ($LASTEXITCODE) { throw 'Could not build the inert recovery result fixture' }
    Copy-Item -LiteralPath $mockExe -Destination "$root\Windows\Recovery\MegaRecovery.exe" -Force
    Set-Content -LiteralPath "$root\Compile.cmd" -Value "@echo off`r`nexit /b 0" -Encoding ascii
    $results = @{
        0 = 'MOCK RECOVERY EXIT 0'
        1 = 'Upload stopped. See the messages above'
        2 = 'Cancelled. No physical upload was started.'
        3 = 'previous firmware and EEPROM were verified after recovery'
        4 = 'Recovery unconfirmed. Do not retry the upload.'
        5 = 'Upload verified, restart unconfirmed.'
    }
    foreach ($code in $results.Keys) {
        $env:WB_MOCK_EXIT = [string]$code
        $log = & "$root\Upload.cmd" sketch 2>&1
        if ($LASTEXITCODE -ne $code -or !($log -match [regex]::Escape($results[$code])) -or
            !($log -match "MOCK RECOVERY EXIT $code") -or $log -match 'All serial ports|Private backup:') {
            throw "Upload.cmd lost recovery result $code or accessed hardware: $log"
        }
    }
    $env:WB_MOCK_EXIT = '99'
    $log = & "$root\Upload.cmd" sketch 2>&1
    if ($LASTEXITCODE -ne 1 -or !($log -match 'Upload stopped. See the messages above') -or
        !($log -match 'MOCK RECOVERY EXIT 99') -or $log -match 'All serial ports|Private backup:') {
        throw "Upload.cmd did not fail closed for an unknown recovery result: $log"
    }
    Write-Host 'Upload.cmd preserved recovery result codes 0 through 5 and failed closed on an unknown code.'
} finally {
    Remove-Item Env:WB_MOCK_EXIT -ErrorAction SilentlyContinue
    foreach ($name in $saved.Keys) { [Environment]::SetEnvironmentVariable($name, $saved[$name]) }
}
exit 0
