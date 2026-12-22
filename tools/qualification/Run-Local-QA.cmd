@echo off
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Run-Local-QA.ps1"
set "rc=%errorlevel%"
pause
exit /b %rc%
