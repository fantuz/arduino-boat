# Exercise the published launchers in a fresh Windows extraction, without a board.
param([Parameter(Mandatory, Position=0)][string]$Archive)
$ErrorActionPreference = 'Stop'
$temp = if ($env:RUNNER_TEMP) { $env:RUNNER_TEMP } else { [IO.Path]::GetTempPath() }
$root = Join-Path $temp ("WB05 " + [IO.Path]::GetRandomFileName())
[IO.Compression.ZipFile]::ExtractToDirectory((Resolve-Path -LiteralPath $Archive).Path, $root)
if (Test-Path -LiteralPath "$root\Build") { throw 'Unexpected prebuilt files in ZIP' }

$saved = @{}
try {
    foreach ($name in 'HTTP_PROXY','HTTPS_PROXY','ARDUINO_NETWORK_PROXY','NO_PROXY') {
        $saved[$name] = [Environment]::GetEnvironmentVariable($name)
        $value = if ($name -eq 'NO_PROXY') { '' } else { 'http://127.0.0.1:1' }
        [Environment]::SetEnvironmentVariable($name, $value)
    }
    $hashes = foreach ($mode in 'sketch','listener') {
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
        (Get-FileHash -LiteralPath $hex -Algorithm SHA256).Hash
    }
    if ($hashes[0] -eq $hashes[1]) { throw 'Sketch and listener produced identical HEX files' }
    Write-Host 'Both portable Mega builds produced distinct HEX files using the extracted tools.'
} finally {
    foreach ($name in $saved.Keys) { [Environment]::SetEnvironmentVariable($name, $saved[$name]) }
}
