[CmdletBinding()]
param([string]$ReportDirectory,[switch]$SelfTest)
$ErrorActionPreference='Stop'
function Read-CandidateReport([string[]]$Lines) {
    $status=@($Lines | Select-String 'AH_LOCAL_CANDIDATE_STATUS=(OBSERVED|UNAVAILABLE)\s*$')
    $dry=@($Lines | Select-String 'AH_LOCAL_CANDIDATE_DRY_PASS raw_unchanged=1 prepared_unchanged=1 installed=0 played=0\s*$')
    $packets=@($Lines | Select-String 'AH_LOCAL_CANDIDATE_EVIDENCE\s+(\{.*\})\s*$')
    if ($status.Count -ne 1 -or $dry.Count -ne 1) { throw 'Missing or duplicate dry evidence status' }
    $kind=$status[0].Matches[0].Groups[1].Value
    if ($kind -eq 'UNAVAILABLE') {
        if ($packets.Count -ne 0) { throw 'Unavailable endpoint emitted a packet' }
        return [pscustomobject]@{status=$kind; packet=$null}
    }
    if ($packets.Count -ne 1) { throw 'Missing or duplicate candidate packet' }
    $packet=$packets[0].Matches[0].Groups[1].Value | ConvertFrom-Json
    if ($packet.schema -cne 'AH_NATIVE_CANDIDATE_EVIDENCE_V1' -or
        $packet.scope -cne 'software_observation_only' -or
        $packet.physical_protection_verified -isnot [bool] -or $packet.physical_protection_verified -or
        $packet.audition_authorized -isnot [bool] -or $packet.audition_authorized -or
        $packet.pcm_installed -isnot [bool] -or $packet.pcm_installed -or
        $packet.mode -cne 'finite' -or $packet.native_rate_hz -ne 48000 -or $packet.channels -ne 2 -or
        $packet.endpoint_sha256 -cnotmatch '^[0-9a-f]{64}$' -or
        $packet.last_installation -cne '0' -or $packet.common_gain -le 0 -or $packet.common_gain -gt 1) {
        throw 'Candidate packet scope or format mismatch'
    }
    foreach ($arm in @($packet.A_without_intervention,$packet.B_with_intervention)) {
        if ($arm.native_sha256 -cnotmatch '^[0-9a-f]{64}$' -or $arm.projected_sha256 -cnotmatch '^[0-9a-f]{64}$' -or
            $null -eq $arm.native_sample_peak -or $null -eq $arm.projected_sample_peak -or
            $arm.native_sample_peak -lt 0 -or $arm.projected_sample_peak -lt 0 -or $arm.projected_sample_peak -gt 1) {
            throw 'Invalid arm evidence'
        }
    }
    return [pscustomobject]@{status=$kind;packet=$packet}
}
if (!$SelfTest) {
    $root=(Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
    $exe=Join-Path $root 'benchmark/rgsml_project_session_tests.exe'
    $qt=Join-Path $root 'bin'
    $provenance=Join-Path $root 'L3_ARTIFACT_PROVENANCE.txt'
    foreach ($required in @($exe,(Join-Path $qt 'Qt6Core.dll'),$provenance)) {
        if (!(Test-Path -LiteralPath $required -PathType Leaf)) { throw "Extract the complete NON-FQ artifact: missing $required" }
    }
    if (!$ReportDirectory) { $ReportDirectory=Join-Path $env:TEMP ('RGSML-AH-DRY-'+[guid]::NewGuid().ToString('N')) }
    if (Test-Path -LiteralPath $ReportDirectory) { throw 'Report directory already exists' }
    $dir=(New-Item -ItemType Directory -Path $ReportDirectory).FullName
    Write-Host "Local report directory: $dir"
    Copy-Item -LiteralPath $provenance -Destination $dir
    $report=Join-Path $dir 'qt-report.txt'
    $keys=@('PATH','QT_QPA_PLATFORM','QT_QUICK_BACKEND','RGSML_PLAYBACK_FIR_ROOT','QTEST_FUNCTION_TIMEOUT','RGSML_AH_LOCAL_DRY_ONLY','RGSML_AH_QML_WORKER_TEST')
    $previous=@{}
    foreach ($key in $keys) { $previous[$key]=[Environment]::GetEnvironmentVariable($key,'Process') }
    try {
        $env:PATH="$(Split-Path -Parent $exe);$qt;$env:PATH"
        $env:QT_QPA_PLATFORM='offscreen'
        $env:QT_QUICK_BACKEND='software'
        $env:RGSML_PLAYBACK_FIR_ROOT=Join-Path $qt 'resources/fir'
        $env:QTEST_FUNCTION_TIMEOUT='600000'
        $env:RGSML_AH_LOCAL_DRY_ONLY='1'
        Remove-Item Env:RGSML_AH_QML_WORKER_TEST -ErrorAction SilentlyContinue
        & $exe 'rpDehumSerialProjectPreflight:48000-2-windows-dry' -maxwarnings 0 -o "$report,txt"
        $code=$LASTEXITCODE
        @("exit_code=$code","test_executable_sha256=$((Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash)","physical_playback=NOT_RUN") |
            Set-Content -LiteralPath (Join-Path $dir 'execution.txt') -Encoding utf8
        if ($code -ne 0 -or !(Test-Path -LiteralPath $report)) { throw "Native dry diagnostic failed: $code" }
        $lines=Get-Content -LiteralPath $report
        if (!($lines | Select-String 'PASS\s+:.*::rpDehumSerialProjectPreflight\(48000-2-windows-dry\)') -or
            !($lines | Select-String 'Totals:.* 0 failed, 0 skipped,')) { throw 'Exact dry test row missing or failed' }
        $result=Read-CandidateReport $lines
        $result.status | Set-Content -LiteralPath (Join-Path $dir 'status.txt') -Encoding ascii
        if ($null -ne $result.packet) {
            $result.packet | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $dir 'candidate.json') -Encoding utf8
        }
        Write-Host "AH_LOCAL_DRY_RESULT=$($result.status); physical_playback=NOT_RUN"
    } finally {
        foreach ($key in $keys) { [Environment]::SetEnvironmentVariable($key,$previous[$key],'Process') }
    }
}
