@echo off
setlocal
rem Candidate Product ordinary-instance AutoMatch endpoint qualification.
rem Explicit direct route; /parallel only changes runtime qualification.
set "RGSML_AM_ENDPOINT_DIRECT_TEST="
set "RGSML_AM_ENDPOINT_BUTTON_TEST="
set "RGSML_L3_LEGACY_ORDINARY_RECOVERY="
set "RGSML_L3_EXISTING_INSTANCE_SEARCH="
set "RGSML_L3_MIXED_ORDINARY_SEARCH="
set "RGSML_AM_PAR_IDLE_QUALIFICATION=0"
if /I "%~1"=="/parallel" set "RGSML_AM_PAR_IDLE_QUALIFICATION=1"
if not "%~1"=="" if /I not "%~1"=="/parallel" (
  echo Usage: %~nx0 [/parallel]
  exit /b 2
)
if not exist "%~dp0bin\RGSMasterLab.exe" (
  echo RGSMasterLab.exe not found. Extract the complete artifact first.
  pause
  exit /b 1
)
start "" "%~dp0bin\RGSMasterLab.exe" --rgsml-automatch-direct-product
endlocal
