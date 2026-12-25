@echo off
setlocal EnableExtensions DisableDelayedExpansion
rem All changes are local to this process. No device is opened or programmed.
set "ROOT=%~dp0"
set "MODE=sketch"
set "FLAGS="
set "RESULT=1"
if /i "%~1"=="listener" (
    set "MODE=listener"
    set "FLAGS=-DBW_SOURCE=Listener -DBW_PANEL=1"
) else if /i not "%~1"=="sketch" if not "%~1"=="" (
    echo Usage: Compile.cmd [sketch ^| listener]
    exit /b 2
)
if not exist "%ROOT%Windows\arduino-cli.exe" goto missing
if not exist "%ROOT%Arduino\WindBridge05\WindBridge05.ino" goto missing
if not exist "%ROOT%Arduino\libraries\BoatWind\library.properties" goto missing
set "PATH=%SystemRoot%\System32;%SystemRoot%"
set "ARDUINO_DIRECTORIES_DATA=%ROOT%Windows\data"
set "ARDUINO_DIRECTORIES_DOWNLOADS=%ROOT%Build\downloads"
set "ARDUINO_DIRECTORIES_USER=%ROOT%Build\user"
set "ARDUINO_BUILD_CACHE_PATH=%ROOT%Build\cache"
set "ARDUINO_UPDATER_ENABLE_NOTIFICATION=false"
set "TEMP=%ROOT%Build\temp"
set "TMP=%TEMP%"
if not exist "%TEMP%\" mkdir "%TEMP%"
if not exist "%TEMP%\" goto failed
if not exist "%ARDUINO_DIRECTORIES_USER%\" mkdir "%ARDUINO_DIRECTORIES_USER%"
echo WindBridge v0.5 - Mega 2560 - %MODE%
"%ROOT%Windows\arduino-cli.exe" compile --config-file "%ROOT%Windows\arduino-cli.yaml" ^
    --fqbn arduino:avr:mega:cpu=atmega2560 --jobs 2 ^
    --libraries "%ROOT%Arduino\libraries" ^
    --build-path "%ROOT%Build\work-%MODE%" --output-dir "%ROOT%Build\%MODE%" ^
    --build-property "compiler.cpp.extra_flags=%FLAGS%" "%ROOT%Arduino\WindBridge05"
if not "%ERRORLEVEL%"=="0" goto failed
if not exist "%ROOT%Build\%MODE%\WindBridge05.ino.hex" goto failed
echo.
echo Compiled successfully. No upload was performed.
echo "%ROOT%Build\%MODE%\WindBridge05.ino.hex"
set "RESULT=0"
goto done
:missing
echo Extract the complete ZIP before compiling. Keep Arduino and Windows beside Compile.cmd.
goto done
:failed
echo Build failed. Ignore any previous HEX files. Check the messages above and Arduino\START.html.
:done
if "%~1"=="" pause
exit /b %RESULT%
