[CmdletBinding()]
param([string]$ReportDirectory,[switch]$SelfTest)
$ErrorActionPreference='Stop'
function Read-FixtureIdentity([string[]]$Lines) {
    $rows=@($Lines | Select-String 'AH_LOCAL_FIXTURE_IDENTITY\s+(\{.*\})\s*$')
    if ($rows.Count -ne 1) { throw 'Missing or duplicate fixture identity' }
    $identity=$rows[0].Matches[0].Groups[1].Value | ConvertFrom-Json
    if ($identity.schema -cne 'AH_LOCAL_FIXTURE_IDENTITY_V1' -or
        $identity.fixture -cne 'deterministic_declip_mode_0' -or $identity.family -cne 'declip' -or
        $identity.raw_sha256 -cnotmatch '^[0-9a-f]{64}$' -or
        $identity.prepared_sha256 -cnotmatch '^[0-9a-f]{64}$' -or
        $identity.native_rate_hz -ne 48000 -or $identity.channels -ne 2 -or
        $identity.frames -cne '256') { throw 'Fixture identity mismatch' }
    return $identity
}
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
if ($SelfTest) {
    $dry='AH_LOCAL_CANDIDATE_DRY_PASS raw_unchanged=1 prepared_unchanged=1 installed=0 played=0'
    $unavailable='AH_LOCAL_CANDIDATE_STATUS=UNAVAILABLE'
    $observed='AH_LOCAL_CANDIDATE_STATUS=OBSERVED'
    $h='a'*64
    $arm=@{native_sha256=$h;projected_sha256=$h;native_sample_peak=0.25;projected_sample_peak=0.125}
    $packet=@{schema='AH_NATIVE_CANDIDATE_EVIDENCE_V1';scope='software_observation_only';
        physical_protection_verified=$false;audition_authorized=$false;pcm_installed=$false;
        mode='finite';native_rate_hz=48000;channels=2;endpoint_sha256=$h;last_installation='0';
        common_gain=0.5;A_without_intervention=$arm;B_with_intervention=$arm}
    $line='AH_LOCAL_CANDIDATE_EVIDENCE '+($packet | ConvertTo-Json -Compress -Depth 8)
    if ((Read-CandidateReport @($unavailable,$dry)).status -ne 'UNAVAILABLE' -or
        (Read-CandidateReport @($observed,$line,$dry)).status -ne 'OBSERVED') { throw 'Parser positive selftest failed' }
    function Assert-Refused([string[]]$Lines) {
        $refused=$false
        try { $null=Read-CandidateReport $Lines } catch { $refused=$true }
        if (!$refused) { throw 'Parser accepted invalid evidence' }
    }
    Assert-Refused @($observed,$dry)
    Assert-Refused @($unavailable,$line,$dry)
    Assert-Refused @($unavailable,$unavailable,$dry)
    Assert-Refused @($observed,$line,$line,$dry)
    Assert-Refused @($unavailable)
    $packet.audition_authorized=$true
    Assert-Refused @($observed,('AH_LOCAL_CANDIDATE_EVIDENCE '+($packet | ConvertTo-Json -Compress -Depth 8)),$dry)
    $packet.audition_authorized=$false
    $packet.pcm_installed=$true
    Assert-Refused @($observed,('AH_LOCAL_CANDIDATE_EVIDENCE '+($packet | ConvertTo-Json -Compress -Depth 8)),$dry)
    $identity=@{schema='AH_LOCAL_FIXTURE_IDENTITY_V1';fixture='deterministic_declip_mode_0';
        family='declip';raw_sha256=$h;prepared_sha256=$h;native_rate_hz=48000;channels=2;frames='256'}
    $identityLine='AH_LOCAL_FIXTURE_IDENTITY '+($identity | ConvertTo-Json -Compress)
    if ((Read-FixtureIdentity @($identityLine)).frames -cne '256') { throw 'Fixture parser selftest failed' }
    foreach ($bad in @(@{rows=@()},@{rows=@($identityLine,$identityLine)},@{rows=@($identityLine.Replace('256','257'))})) {
        $refused=$false
        try { $null=Read-FixtureIdentity $bad.rows } catch { $refused=$true }
        if (!$refused) { throw 'Fixture parser accepted invalid identity' }
    }
    Write-Host 'AH_LOCAL_REPORT_PARSER_SELFTEST=PASS'
    return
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
        $identity=Read-FixtureIdentity $lines
        $identity | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $dir 'fixture.json') -Encoding utf8
        $result=Read-CandidateReport $lines
        $result.status | Set-Content -LiteralPath (Join-Path $dir 'status.txt') -Encoding ascii
        if ($null -ne $result.packet) {
            $result.packet | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $dir 'candidate.json') -Encoding utf8
        }
        $names=@('qt-report.txt','execution.txt','status.txt','L3_ARTIFACT_PROVENANCE.txt','fixture.json')
        if ($result.status -eq 'OBSERVED') { $names+= 'candidate.json' }
        $files=@(foreach ($name in $names) {
            $file=Get-Item -LiteralPath (Join-Path $dir $name)
            [ordered]@{name=$name;bytes=$file.Length;sha256=(Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash.ToLowerInvariant()}
        })
        [ordered]@{schema='AH_LOCAL_DRY_MANIFEST_V1';scope='software_observation_only';
            status=$result.status;physical_playback='NOT_RUN';audition_authorized=$false;files=$files} |
            ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $dir 'manifest.json') -Encoding utf8
        Write-Host "AH_LOCAL_DRY_RESULT=$($result.status); physical_playback=NOT_RUN"
    } finally {
        foreach ($key in $keys) { [Environment]::SetEnvironmentVariable($key,$previous[$key],'Process') }
    }
}
