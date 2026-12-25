@echo off
setlocal EnableExtensions DisableDelayedExpansion
if not "%~1"=="" (
    echo Usage: Backup.cmd
    exit /b 2
)
"%~dp0Windows\Recovery\MegaRecovery.exe" backup
set "RESULT=%ERRORLEVEL%"
pause
exit /b %RESULT%
