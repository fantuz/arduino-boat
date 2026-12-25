@echo off
setlocal EnableExtensions DisableDelayedExpansion
if not "%~2"=="" goto usage
if /i "%~1"=="check" goto check
if not "%~1"=="" goto usage
"%~dp0Windows\Recovery\MegaRecovery.exe" restore
set "RESULT=%ERRORLEVEL%"
pause
exit /b %RESULT%
:check
"%~dp0Windows\Recovery\MegaRecovery.exe" check
exit /b %ERRORLEVEL%
:usage
echo Usage: Restore.cmd [check]
exit /b 2
