[CmdletBinding()]
param([Parameter(Mandatory=$true)][string]$ReportDirectory,
      [Parameter(Mandatory=$true)][ValidatePattern('^[0-9a-f]{40}$')][string]$ExpectedCommit,
      [Parameter(Mandatory=$true)][ValidatePattern('^[0-9]+$')][string]$ExpectedRun)
$ErrorActionPreference='Stop'
$root=(Resolve-Path -LiteralPath $ReportDirectory).Path
function Read-LocalJson([string]$Name) {
    Get-Content -LiteralPath (Join-Path $root $Name) -Raw | ConvertFrom-Json
}
$m=Read-LocalJson 'manifest.json'
if ($m.schema -cne 'AH_LOCAL_DRY_MANIFEST_V1' -or $m.scope -cne 'software_observation_only' -or
    $m.physical_playback -cne 'NOT_RUN' -or $m.audition_authorized -isnot [bool] -or $m.audition_authorized -or
    $m.status -cnotin @('OBSERVED','UNAVAILABLE')) { throw 'Manifest scope invalid' }
$expected=@('qt-report.txt','execution.txt','status.txt','L3_ARTIFACT_PROVENANCE.txt','fixture.json')
if ($m.status -ceq 'OBSERVED') { $expected+='candidate.json' }
if (@($m.files).Count -ne $expected.Count) { throw 'Manifest inventory count mismatch' }
$seen=@()
foreach ($entry in $m.files) {
    if ($entry.name -cnotin $expected -or $entry.name -cin $seen -or
        $entry.sha256 -cnotmatch '^[0-9a-f]{64}$') { throw 'Unexpected manifest item' }
    $seen+=$entry.name
    $file=Get-Item -LiteralPath (Join-Path $root $entry.name)
    if ($file.PSIsContainer -or ($file.Attributes -band [IO.FileAttributes]::ReparsePoint) -or
        $file.Length -ne $entry.bytes -or
        (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash.ToLowerInvariant() -cne $entry.sha256) {
        throw "Evidence bytes differ: $($entry.name)"
    }
}
if ($m.status -ceq 'UNAVAILABLE' -and (Test-Path -LiteralPath (Join-Path $root 'candidate.json'))) {
    throw 'Unavailable endpoint has stray candidate'
}
function Require-One([string[]]$Lines,[string]$Pattern) {
    $rows=@($Lines | Select-String -CaseSensitive -Pattern $Pattern)
    if ($rows.Count -ne 1) { throw "Missing or duplicate evidence: $Pattern" }
    return $rows[0]
}
$prov=Get-Content -LiteralPath (Join-Path $root 'L3_ARTIFACT_PROVENANCE.txt')
$null=Require-One $prov ('^commit='+$ExpectedCommit+'$')
$null=Require-One $prov ('^run='+$ExpectedRun+'$')
$null=Require-One $prov '^qualification=NONFQ$'
$null=Require-One $prov '^physical_playback=NOT_RUN$'
$execution=Get-Content -LiteralPath (Join-Path $root 'execution.txt')
$null=Require-One $execution '^exit_code=0$'
$null=Require-One $execution '^physical_playback=NOT_RUN$'
$exeHash=(Require-One $execution '^test_executable_sha256=([A-Fa-f0-9]{64})$').Matches[0].Groups[1].Value
$status=(Get-Content -LiteralPath (Join-Path $root 'status.txt') -Raw).Trim()
if ($status -cne $m.status) { throw 'Status disagreement' }
$log=Get-Content -LiteralPath (Join-Path $root 'qt-report.txt')
$null=Require-One $log 'PASS\s+:.*::rpDehumSerialProjectPreflight\(48000-2-windows-dry\)'
$null=Require-One $log 'Totals:.* 0 failed, 0 skipped,'
$null=Require-One $log 'AH_LOCAL_CANDIDATE_DRY_PASS raw_unchanged=1 prepared_unchanged=1 installed=0 played=0\s*$'
$null=Require-One $log ('AH_LOCAL_CANDIDATE_STATUS='+$status+'\s*$')
$fixtureLine=(Require-One $log 'AH_LOCAL_FIXTURE_IDENTITY\s+(\{.*\})\s*$').Matches[0].Groups[1].Value
$fixture=Read-LocalJson 'fixture.json'
if (($fixture | ConvertTo-Json -Compress -Depth 8) -cne
    (($fixtureLine | ConvertFrom-Json) | ConvertTo-Json -Compress -Depth 8) -or
    $fixture.schema -cne 'AH_LOCAL_FIXTURE_IDENTITY_V1' -or $fixture.fixture -cne 'deterministic_declip_mode_0' -or
    $fixture.family -cne 'declip' -or $fixture.raw_sha256 -cnotmatch '^[0-9a-f]{64}$' -or
    $fixture.prepared_sha256 -cnotmatch '^[0-9a-f]{64}$' -or $fixture.native_rate_hz -ne 48000 -or
    $fixture.channels -ne 2 -or $fixture.frames -cne '256') { throw 'Fixture log/file identity mismatch' }
$candidate=$null
$rows=@($log | Select-String 'AH_LOCAL_CANDIDATE_EVIDENCE\s+(\{.*\})\s*$')
if ($status -ceq 'OBSERVED') {
    if ($rows.Count -ne 1) { throw 'Candidate log row missing or duplicated' }
    $candidate=Read-LocalJson 'candidate.json'
    if (($candidate | ConvertTo-Json -Compress -Depth 8) -cne
        (($rows[0].Matches[0].Groups[1].Value | ConvertFrom-Json) | ConvertTo-Json -Compress -Depth 8) -or
        $candidate.schema -cne 'AH_NATIVE_CANDIDATE_EVIDENCE_V1' -or
        $candidate.scope -cne 'software_observation_only' -or
        $candidate.audition_authorized -isnot [bool] -or $candidate.audition_authorized -or
        $candidate.physical_protection_verified -isnot [bool] -or $candidate.physical_protection_verified -or
        $candidate.pcm_installed -isnot [bool] -or $candidate.pcm_installed -or
        $candidate.mode -cne 'finite' -or $candidate.family -ne 0 -or
        $candidate.native_rate_hz -ne 48000 -or $candidate.channels -ne 2 -or
        $candidate.last_installation -cne '0' -or $candidate.endpoint_sha256 -cnotmatch '^[0-9a-f]{64}$' -or
        $candidate.predecessor_sha256 -cnotmatch '^[0-9a-f]{64}$' -or
        $candidate.candidate_sha256 -cnotmatch '^[0-9a-f]{64}$') { throw 'Candidate log/file scope mismatch' }
    foreach ($arm in @($candidate.A_without_intervention,$candidate.B_with_intervention)) {
        if ($arm.native_sha256 -cnotmatch '^[0-9a-f]{64}$' -or
            $arm.projected_sha256 -cnotmatch '^[0-9a-f]{64}$') { throw 'Invalid arm hash' }
    }
    $equal=$candidate.A_without_intervention.projected_sha256 -ceq $candidate.B_with_intervention.projected_sha256
    if ($candidate.projected_arms_equal -isnot [bool] -or $candidate.projected_arms_equal -ne $equal) {
        throw 'Projected arm equality mismatch'
    }
} elseif ($rows.Count -ne 0) { throw 'Unexpected candidate row' }
$reason=if ($status -ceq 'UNAVAILABLE') {'NATIVE_ENDPOINT_UNAVAILABLE'} elseif ($equal) {'PROJECTED_ARMS_EQUAL'} else {'EXTERNAL_AUTHORITIES_AND_PHYSICAL_GATE_REQUIRED'}
[ordered]@{
    schema='AH_LOCAL_DRY_REVIEW_V1';expected_commit=$ExpectedCommit;expected_run=$ExpectedRun
    test_executable_sha256=$exeHash.ToLowerInvariant();fixture_sha256=$fixture.raw_sha256
    manifest_sha256=(Get-FileHash -LiteralPath (Join-Path $root 'manifest.json') -Algorithm SHA256).Hash.ToLowerInvariant()
    report_consistent=$true;native_observation=$status;physical_readiness='NOT_ESTABLISHED'
    physical_playback='NOT_RUN';audition_authorized=$false;next_gate=$reason
} | ConvertTo-Json -Depth 4
