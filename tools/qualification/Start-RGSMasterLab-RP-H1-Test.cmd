@echo off
setlocal
set "RGSML_RP_EXE=%~dp0bin\RGSMasterLab.exe"
set "RGSML_RP_PROVENANCE=%~dp0L3_ARTIFACT_PROVENANCE.txt"
if not exist "%RGSML_RP_EXE%" (
  echo RGSMasterLab.exe not found. Extract the complete artifact first.
  pause
  exit /b 1
)
powershell -NoProfile -Command "$ErrorActionPreference='Stop'; $dir=Join-Path $env:TEMP ('RGSML-RP-H1-'+[guid]::NewGuid().ToString('N')); [void](New-Item -ItemType Directory -Path $dir); $o=Join-Path $dir 'stdout.txt'; $e=Join-Path $dir 'stderr.txt'; if(Test-Path -LiteralPath $env:RGSML_RP_PROVENANCE){Copy-Item -LiteralPath $env:RGSML_RP_PROVENANCE -Destination $dir}; $env:RGSML_RP_H1_PHYSICAL_SHOT_DIR=$dir; $p=Start-Process -FilePath $env:RGSML_RP_EXE -ArgumentList @('--rgsml-rp-raw-preview','--rgsml-rp-raw-evidence','--rgsml-rp-h1-evidence') -PassThru -Wait -RedirectStandardOutput $o -RedirectStandardError $e; Write-Host ('Exit code: '+$p.ExitCode); Get-Content -LiteralPath $o; Get-Content -LiteralPath $e; Write-Host ('Reports: '+$dir); exit $p.ExitCode"
set "RGSML_RP_EXIT=%ERRORLEVEL%"
pause
exit /b %RGSML_RP_EXIT%
