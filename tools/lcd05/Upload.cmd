@echo off
setlocal EnableExtensions DisableDelayedExpansion
rem Only the final, confirmed PowerShell command can open a physical port.
set "RESULT=1"
set "PAUSE_AT_END="
if "%~1"=="" set "PAUSE_AT_END=yes"
set "TEST_ONLY="
if /i "%~1"=="test" (
    set "TEST_ONLY=yes"
    shift /1
)
set "MODE=sketch"
if /i "%~1"=="listener" set "MODE=listener"
if not "%~1"=="" if /i not "%~1"=="%MODE%" goto usage
if not "%~2"=="" goto usage
pushd "%~dp0" || exit /b 1
set "PATH=%SystemRoot%\System32;%SystemRoot%"
set "WB_AVR=.\Windows\data\packages\arduino\tools\avrdude\8.0.0-arduino1"
set "WB_EXE=%WB_AVR%\bin\avrdude.exe"
set "WB_CONF=%WB_AVR%\etc\avrdude.conf"
set "WB_HEX=Build\%MODE%\WindBridge05.ino.hex"
if not exist "%WB_EXE%" goto missing
if not exist "%WB_CONF%" goto missing
if not exist "Compile.cmd" goto missing

rem Always rebuild the selected profile. Never upload an old or bootloader HEX.
call Compile.cmd %MODE%
if not "%ERRORLEVEL%"=="0" goto stopped
if not exist "%WB_HEX%" goto missing
echo.
echo Virtual Mega 2560 test - no USB port is opened.
"%WB_EXE%" -N -C "%WB_CONF%" -patmega2560 -cdryrun -D "-Uflash:w:%WB_HEX%:i"
if not "%ERRORLEVEL%"=="0" goto stopped
if defined TEST_ONLY (
    echo Virtual upload verified. No hardware was accessed.
    set "RESULT=0"
    goto done
)

echo.
echo REAL UPLOAD - Mega 2560 - %MODE%
echo This replaces the current sketch. Keep the original 2021 box disconnected.
echo To keep the existing sketch and settings, cancel and run Backup.cmd first.
echo Use a spare Mega on the bench, isolated from the boat and all serial buses.
echo Close serial monitors. Confirm the USB port in Device Manager.
echo Press Enter at either prompt to cancel.
rem Read input as data in PowerShell. Never substitute a typed port into batch code.
rem Keep signature checking and automatic verification enabled. No erase or fuse command.
"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoProfile -Command ^
    "$ErrorActionPreference = 'Stop';" ^
    "$ports = @([IO.Ports.SerialPort]::GetPortNames() | Sort-Object -Unique);" ^
    "if (!$ports.Count) { Write-Host 'No COM ports found. See Arduino\START.html for USB setup.'; exit 2 };" ^
    "Write-Host ('Serial ports (all devices): ' + ($ports -join ', '));" ^
    "$port = (Read-Host 'Mega USB port, e.g. COM7').Trim().ToUpperInvariant();" ^
    "if ($port -notmatch '^COM[1-9][0-9]{0,3}$' -or $port -notin $ports) { exit 2 };" ^
    "$confirm = 'UPLOAD ' + $port;" ^
    "if ((Read-Host ('To replace the sketch, type ' + $confirm)) -cne $confirm) { exit 2 };" ^
    "if ($port -notin [IO.Ports.SerialPort]::GetPortNames()) { exit 2 };" ^
    "& $env:WB_EXE -N -C $env:WB_CONF -patmega2560 -cwiring ('-P' + $port) -b115200 -D ('-Uflash:w:' + $env:WB_HEX + ':i');" ^
    "if ($LASTEXITCODE -ne 0) { exit 1 }; exit 0"
if "%ERRORLEVEL%"=="2" goto cancelled
if not "%ERRORLEVEL%"=="0" goto failed
echo Upload verified on the Mega 2560.
set "RESULT=0"
goto done

:usage
echo Usage: Upload.cmd [test] [sketch ^| listener]
exit /b 2
:missing
echo Missing kit files. Extract the complete ZIP to a writable folder.
:stopped
echo Stopped before opening a USB port.
goto done
:cancelled
echo Cancelled. No physical upload was started.
set "RESULT=2"
goto done
:failed
echo Upload could not be verified. Check the board, port and cable before retrying.
echo Leave the board disconnected from the boat until the sketch is verified.
:done
popd
if defined PAUSE_AT_END pause
exit /b %RESULT%
