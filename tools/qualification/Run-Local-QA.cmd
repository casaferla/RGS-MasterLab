@echo off
powershell.exe -NoProfile -File "%~dp0Run-Local-QA.ps1"
set "rc=%errorlevel%"
pause
exit /b %rc%
