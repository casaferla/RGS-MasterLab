@echo off
setlocal
set "RGSML_AM_PAR_IDLE_QUALIFICATION=1"
if not exist "%~dp0bin\RGSMasterLab.exe" (
  echo RGSMasterLab.exe not found. Extract the complete artifact first.
  pause
  exit /b 1
)
start "" "%~dp0bin\RGSMasterLab.exe"
endlocal
