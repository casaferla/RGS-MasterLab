@echo off
setlocal
if not exist "%~dp0benchmark\run_ah_local_candidate_evidence.ps1" (
  echo Extract the complete NON-FQ artifact first.
  pause
  exit /b 1
)
powershell -NoProfile -File "%~dp0benchmark\run_ah_local_candidate_evidence.ps1"
set "RGSML_AH_EXIT=%ERRORLEVEL%"
pause
exit /b %RGSML_AH_EXIT%
