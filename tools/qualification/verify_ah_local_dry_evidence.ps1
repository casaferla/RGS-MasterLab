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
