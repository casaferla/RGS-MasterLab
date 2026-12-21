[CmdletBinding()]
param(
    [ValidateSet('Standard', 'Extended')][string]$Mode = 'Standard',
    [string]$OutputDirectory = '',
    [string]$ArtifactRoot = '',
    [int]$Seed = 709,
    [switch]$InjectControlledFailure
)

$ErrorActionPreference = 'Stop'

function Resolve-ArtifactRoot {
    param([string]$Explicit)
    if ($Explicit) {
        $full = [IO.Path]::GetFullPath($Explicit)
        if (!(Test-Path -LiteralPath (Join-Path $full 'autoheal\bin') -PathType Container)) {
            throw "Artifact root does not contain autoheal\bin: $full"
        }
        return $full
    }
    $candidates = @($PSScriptRoot, (Join-Path $PSScriptRoot '..'), (Join-Path $PSScriptRoot '..\..'))
    foreach ($candidate in $candidates) {
        $full = [IO.Path]::GetFullPath($candidate)
        if (Test-Path -LiteralPath (Join-Path $full 'autoheal\bin') -PathType Container) {
            return $full
        }
    }
    throw 'Cannot locate extracted artifact root (autoheal\bin). Pass -ArtifactRoot.'
}

$root = Resolve-ArtifactRoot -Explicit $ArtifactRoot
$exe = Join-Path $root 'autoheal\bin\rgsml_autoheal_local_dry.exe'
$fixtures = Join-Path $root 'autoheal\fixtures\AUTOHEAL_M04_FIXTURES.json'

if (!(Test-Path -LiteralPath $exe -PathType Leaf)) {
    Write-Error "UNAVAILABLE: missing local dry runner $exe"
    exit 2
}
if (!(Test-Path -LiteralPath $fixtures -PathType Leaf)) {
    Write-Error "UNAVAILABLE: missing fixture manifest $fixtures"
    exit 2
}

if (!$OutputDirectory) {
    $stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
    $OutputDirectory = Join-Path $env:TEMP ("RGSML-AutoHeal-LocalDry-$Mode-$stamp-" + ([guid]::NewGuid().ToString('N').Substring(0, 8)))
}
$outFull = [IO.Path]::GetFullPath($OutputDirectory)
if (Test-Path -LiteralPath $outFull) {
    $existing = @(Get-ChildItem -LiteralPath $outFull -Force -ErrorAction SilentlyContinue)
    if ($existing.Count -ne 0) { throw "Output directory is not empty: $outFull" }
} else {
    $null = New-Item -ItemType Directory -Force -Path $outFull
}
$logDir = Join-Path $outFull 'logs'
$null = New-Item -ItemType Directory -Force -Path $logDir

$modeLower = $Mode.ToLowerInvariant()
$stdoutLog = Join-Path $logDir 'local_dry.stdout.log'
$stderrLog = Join-Path $logDir 'local_dry.stderr.log'
$runnerArgs = @('--mode', $modeLower, '--output-dir', $outFull, '--seed', [string]$Seed)

$injected = $false
if ($InjectControlledFailure) {
    $env:RGSML_AH_LOCAL_DRY_INJECT_FAILURE = '1'
    $injected = $true
}
try {
    & $exe @runnerArgs 1> $stdoutLog 2> $stderrLog
    $code = $LASTEXITCODE
} finally {
    if ($injected) { Remove-Item Env:RGSML_AH_LOCAL_DRY_INJECT_FAILURE -ErrorAction SilentlyContinue }
}

$summaryPath = Join-Path $outFull 'local_dry_summary.json'
$legacyInfo = [ordered]@{
    status = 'SKIP'
    reason = 'legacy complete-artifact Qt assets absent'
    report_directory = $null
    exit_code = $null
}
$legacyScript = Join-Path $root 'benchmark\run_ah_local_candidate_evidence.ps1'
$legacyExe = Join-Path $root 'benchmark\rgsml_project_session_tests.exe'
$legacyQt = Join-Path $root 'bin\Qt6Core.dll'
$legacyProv = Join-Path $root 'L3_ARTIFACT_PROVENANCE.txt'
if ((Test-Path -LiteralPath $legacyScript -PathType Leaf) -and
    (Test-Path -LiteralPath $legacyExe -PathType Leaf) -and
    (Test-Path -LiteralPath $legacyQt -PathType Leaf) -and
    (Test-Path -LiteralPath $legacyProv -PathType Leaf)) {
    $legacyDir = Join-Path $outFull 'legacy-qt'
    $legacyOut = Join-Path $logDir 'legacy_qt.stdout.log'
    $legacyErr = Join-Path $logDir 'legacy_qt.stderr.log'
    $legacyCode = 2
    try {
        & $legacyScript -ReportDirectory $legacyDir 1> $legacyOut 2> $legacyErr
        $legacyCode = $LASTEXITCODE
    } catch {
        Add-Content -LiteralPath $legacyErr -Value ("EXCEPTION=" + $_.Exception.Message)
        $legacyCode = 2
    }
    $legacyStatus = 'UNAVAILABLE'
    $legacyManifest = Join-Path $legacyDir 'manifest.json'
    if (Test-Path -LiteralPath $legacyManifest -PathType Leaf) {
        try {
            $lm = Get-Content -LiteralPath $legacyManifest -Raw | ConvertFrom-Json
            if ($lm.status -ceq 'OBSERVED' -or $lm.status -ceq 'UNAVAILABLE') { $legacyStatus = [string]$lm.status }
            else { $legacyStatus = 'UNAVAILABLE' }
        } catch { $legacyStatus = 'UNAVAILABLE' }
    }
    if ($legacyCode -eq 0 -and ($legacyStatus -eq 'OBSERVED' -or $legacyStatus -eq 'UNAVAILABLE')) {
        $legacyInfo = [ordered]@{ status = $legacyStatus; reason = 'existing Qt ProjectSession Declip dry row executed'; report_directory = $legacyDir; exit_code = $legacyCode }
    } else {
        $legacyInfo = [ordered]@{ status = 'FAIL'; reason = "legacy Qt dry row failed exit=$legacyCode"; report_directory = $legacyDir; exit_code = $legacyCode }
        if ($code -eq 0) { $code = 1 }
    }
} elseif (Test-Path -LiteralPath $legacyScript -PathType Leaf) {
    $legacyInfo.reason = 'legacy Qt dry assets incomplete in this artifact (explicit SKIP, not PASS)'
}

if (Test-Path -LiteralPath $summaryPath -PathType Leaf) {
    try {
        $summary = Get-Content -LiteralPath $summaryPath -Raw | ConvertFrom-Json
        $summary | Add-Member -NotePropertyName 'legacy_qt' -NotePropertyValue ([pscustomobject]$legacyInfo) -Force
        $summary | Add-Member -NotePropertyName 'wrapper' -NotePropertyValue ([pscustomobject]@{ script='Run-AutoHeal-Local-Dry.ps1'; inject_controlled_failure=[bool]$InjectControlledFailure }) -Force
        $summary | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $summaryPath -Encoding UTF8
    } catch {
        Write-Warning ("Could not augment local_dry_summary.json: " + $_.Exception.Message)
    }
}

Write-Host ("AH_LOCAL_DRY_WRAPPER exit_code=$code legacy_qt=" + $legacyInfo.status + " output=" + $outFull)
exit $code
