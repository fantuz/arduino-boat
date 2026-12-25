@echo off
setlocal EnableExtensions DisableDelayedExpansion
rem Only MegaRecovery can open a physical port. Never fall back to an
rem unguarded programmer if backup, verification or the upload fails.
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
set "WB_BIN=Build\%MODE%\WindBridge05.ino.bin"
set "WB_COPY=Windows\data\packages\arduino\tools\avr-gcc\7.3.0-atmel3.6.1-arduino7\bin\avr-objcopy.exe"
set "WB_RECOVERY=Windows\Recovery\MegaRecovery.exe"
if not exist "%WB_EXE%" goto missing
if not exist "%WB_CONF%" goto missing
if not exist "%WB_COPY%" goto missing
if not exist "%WB_RECOVERY%" goto missing
if not exist "Compile.cmd" goto missing

rem Always rebuild the selected profile. Never upload an old or bootloader HEX.
call Compile.cmd %MODE%
if not "%ERRORLEVEL%"=="0" goto stopped
if not exist "%WB_HEX%" goto missing
echo.
echo Virtual Mega 2560 test - no USB port is opened.
"%WB_COPY%" -I ihex -O binary --gap-fill 0xff "%WB_HEX%" "%WB_BIN%"
if not "%ERRORLEVEL%"=="0" goto stopped
rem Compare the exact binary for the recovery utility against the HEX programmed virtually.
"%WB_EXE%" -N -C "%WB_CONF%" -patmega2560 -cdryrun -D "-Uflash:w:%WB_HEX%:i" "-Uflash:v:%WB_BIN%:r"
if not "%ERRORLEVEL%"=="0" goto stopped
if defined TEST_ONLY goto virtual

echo.
echo REAL UPLOAD - Mega 2560 - %MODE%
echo Confirm the isolated Mega's USB port in Device Manager.
echo A fresh verified backup of firmware and EEPROM is required before writing.
echo The backup folder will include operation.log with the steps and final result.
"%WB_RECOVERY%" upload %MODE%
if "%ERRORLEVEL%"=="2" goto cancelled
if "%ERRORLEVEL%"=="3" goto restored
if "%ERRORLEVEL%"=="4" goto unconfirmed
if "%ERRORLEVEL%"=="5" goto restart
if not "%ERRORLEVEL%"=="0" goto failed
set "RESULT=0"
goto done

:virtual
"%WB_RECOVERY%" test-upload %MODE%
if not "%ERRORLEVEL%"=="0" goto stopped
echo Virtual upload verified. No hardware was accessed.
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
:restored
echo Upload failed. The previous firmware and EEPROM were verified after recovery.
echo Check the isolated board before reconnecting anything.
set "RESULT=3"
goto done
:unconfirmed
echo Recovery unconfirmed. Do not retry the upload. See Arduino\START.html.
echo Keep the board isolated and preserve the printed backup folder.
set "RESULT=4"
goto done
:restart
echo Upload verified, restart unconfirmed. Check the isolated board.
set "RESULT=5"
goto done
:failed
echo Upload stopped. See the messages above and Arduino\START.html.
echo Keep the board isolated and preserve the backup folder.
:done
popd
if defined PAUSE_AT_END pause
exit /b %RESULT%
