[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$ArtifactRoot,
    [Parameter(Mandatory = $true)][string]$BuildDir,
    [string]$SourceRoot = '',
    [string]$Configuration = 'Release'
)

$ErrorActionPreference = 'Stop'

if (!$SourceRoot) {
    $SourceRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..'))
} else {
    $SourceRoot = [IO.Path]::GetFullPath($SourceRoot)
}
$ArtifactRoot = [IO.Path]::GetFullPath($ArtifactRoot)
$BuildDir = [IO.Path]::GetFullPath($BuildDir)
if (!(Test-Path -LiteralPath $BuildDir -PathType Container)) { throw "Build directory missing: $BuildDir" }
if (!(Test-Path -LiteralPath $ArtifactRoot -PathType Container)) { throw "Artifact root missing: $ArtifactRoot" }

function Get-Sha256Lower {
    param([string]$Path)
    return (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant()
}

function Find-BuiltExe {
    param([string]$Name, [bool]$Required)
    $hits = @(Get-ChildItem -LiteralPath $BuildDir -Recurse -File -Filter $Name -ErrorAction SilentlyContinue)
    if ($hits.Count -eq 0) {
        if ($Required) { throw "Required runner not found in build tree: $Name under $BuildDir" }
        return $null
    }
    if ($hits.Count -gt 1) {
        $filtered = @($hits | Where-Object { $_.FullName -match ('\\' + [regex]::Escape($Configuration) + '\\') })
        if ($filtered.Count -eq 1) { $hits = $filtered }
    }
    if ($hits.Count -ne 1) {
        if ($Required) { throw "Runner not unique in build tree: $Name hits=$($hits.Count) -> $($hits.FullName -join '; ')" }
        $preferred = @($hits | Where-Object { $_.FullName -match ('\\' + [regex]::Escape($Configuration) + '\\') })
        if ($preferred.Count -ge 1) { return $preferred[0] }
        return $hits[0]
    }
    return $hits[0]
}

$requiredRunners = @(
    'rgsml_autoheal_m02_experimental.exe',
    'rgsml_autoheal_m02_fixture_bounds.exe',
    'autoheal_m03_experiment.exe',
    'autoheal_m03_independent_findings.exe',
    'rgsml_autoheal_local_dry.exe',
    'rgsml_autoheal_m05_e2e.exe'
)
$optionalRunners = @()

$autohealRoot = Join-Path $ArtifactRoot 'autoheal'
$binDir = Join-Path $autohealRoot 'bin'
$scriptsDir = Join-Path $autohealRoot 'scripts'
$fixturesDir = Join-Path $autohealRoot 'fixtures'
$manifestDir = Join-Path $autohealRoot 'manifest'
$instructionsDir = Join-Path $autohealRoot 'instructions'
foreach ($dir in @($binDir, $scriptsDir, $fixturesDir, $manifestDir, $instructionsDir)) {
    $null = New-Item -ItemType Directory -Force -Path $dir
}

$copiedRunners = New-Object System.Collections.ArrayList
foreach ($name in $requiredRunners) {
    $hit = Find-BuiltExe -Name $name -Required $true
    Copy-Item -LiteralPath $hit.FullName -Destination (Join-Path $binDir $name) -Force
    $null = $copiedRunners.Add([pscustomobject]@{ name = $name; source = $hit.FullName; bytes = (Get-Item -LiteralPath $hit.FullName).Length; sha256 = Get-Sha256Lower -Path $hit.FullName })
}
$m05Available = $true
foreach ($name in $optionalRunners) {
    $hit = Find-BuiltExe -Name $name -Required $false
    if ($null -ne $hit) {
        Copy-Item -LiteralPath $hit.FullName -Destination (Join-Path $binDir $name) -Force
        $m05Available = $true
        $null = $copiedRunners.Add([pscustomobject]@{ name = $name; source = $hit.FullName; bytes = (Get-Item -LiteralPath $hit.FullName).Length; sha256 = Get-Sha256Lower -Path $hit.FullName })
    }
}

# Runtime dependencies: the runners are native MSVC executables. Stage the
# standard MSVC runtime DLLs when present so the extracted NON-FQ folder is
# self-contained; system UCRT DLLs remain OS components.
$runtimeCandidates = @('vcruntime140.dll', 'vcruntime140_1.dll', 'msvcp140.dll', 'concrt140.dll')
$stagedRuntime = New-Object System.Collections.ArrayList
foreach ($dll in $runtimeCandidates) {
    $candidates = @(
        (Join-Path $env:SystemRoot ('System32\' + $dll))
    )
    foreach ($candidate in $candidates) {
        if (Test-Path -LiteralPath $candidate -PathType Leaf) {
            $target = Join-Path $binDir $dll
            Copy-Item -LiteralPath $candidate -Destination $target -Force
            $null = $stagedRuntime.Add([pscustomobject]@{ name = $dll; source = $candidate; bytes = (Get-Item -LiteralPath $target).Length; sha256 = Get-Sha256Lower -Path $target })
            break
        }
    }
}

function Copy-ScriptToArtifact {
    param([string]$Name)
    $src = Join-Path $SourceRoot ('tools\qualification\' + $Name)
    if (!(Test-Path -LiteralPath $src -PathType Leaf)) { throw "Required script missing: $src" }
    Copy-Item -LiteralPath $src -Destination (Join-Path $scriptsDir $Name) -Force
    return $src
}
foreach ($name in @('Run-AutoHeal-Cumulative-QA.ps1', 'Run-AutoHeal-Local-Dry.ps1', 'run_ah_local_candidate_evidence.ps1', 'verify_ah_local_dry_evidence.ps1')) {
    $src = Copy-ScriptToArtifact -Name $name
    if ($name -ceq 'Run-AutoHeal-Cumulative-QA.ps1' -or $name -ceq 'Run-AutoHeal-Local-Dry.ps1') {
        Copy-Item -LiteralPath $src -Destination (Join-Path $ArtifactRoot $name) -Force
    }
}

$fixtureSrc = Join-Path $SourceRoot 'tools\qualification\autoheal_m04_fixtures.json'
if (!(Test-Path -LiteralPath $fixtureSrc -PathType Leaf)) { throw "Fixture manifest missing: $fixtureSrc" }
$fixtureDst = Join-Path $fixturesDir 'AUTOHEAL_M04_FIXTURES.json'
Copy-Item -LiteralPath $fixtureSrc -Destination $fixtureDst -Force

$docSrc = Join-Path $SourceRoot 'docs\architecture\AUTOHEAL_M04_CUMULATIVE_QA.md'
if (!(Test-Path -LiteralPath $docSrc -PathType Leaf)) { throw "Instruction document missing: $docSrc" }
Copy-Item -LiteralPath $docSrc -Destination (Join-Path $instructionsDir 'AUTOHEAL_CUMULATIVE_QA.md') -Force
Copy-Item -LiteralPath $docSrc -Destination (Join-Path $ArtifactRoot 'AUTOHEAL_CUMULATIVE_QA.md') -Force

$launcherPath = Join-Path $ArtifactRoot 'Start-AutoHeal-Cumulative-QA.cmd'
$launcher = "@echo off`r`nsetlocal`r`npowershell -NoProfile -ExecutionPolicy Bypass -File `"%~dp0Run-AutoHeal-Cumulative-QA.ps1`" %*`r`nexit /b %ERRORLEVEL%`r`n"
[IO.File]::WriteAllText($launcherPath, $launcher, [System.Text.Encoding]::ASCII)

# Provenance from existing artifact record when present, otherwise git HEAD.
$sourceCommit = 'UNKNOWN'
$ciRun = 'LOCAL'
$qualification = 'NONFQ'
$provPath = Join-Path $ArtifactRoot 'L3_ARTIFACT_PROVENANCE.txt'
if (Test-Path -LiteralPath $provPath -PathType Leaf) {
    foreach ($line in @(Get-Content -LiteralPath $provPath)) {
        if ($line -match '^commit=(.+)$') { $sourceCommit = $Matches[1].Trim() }
        elseif ($line -match '^run=(.+)$') { $ciRun = $Matches[1].Trim() }
        elseif ($line -match '^qualification=(.+)$') { $qualification = $Matches[1].Trim() }
    }
} else {
    try {
        $gitHead = (git -C $SourceRoot rev-parse HEAD 2>$null | Out-String).Trim()
        if ($gitHead -match '^[0-9a-f]{40}$') { $sourceCommit = $gitHead }
    } catch { }
    $provLine = @("commit=$sourceCommit", "run=$ciRun", "configuration=$Configuration", "qualification=$qualification", "physical_playback=NOT_RUN")
    $provLine | Set-Content -LiteralPath (Join-Path $manifestDir 'PROVENANCE.txt') -Encoding ASCII
}
if (Test-Path -LiteralPath $provPath -PathType Leaf) {
    Copy-Item -LiteralPath $provPath -Destination (Join-Path $manifestDir 'L3_ARTIFACT_PROVENANCE.txt') -Force
}

$fileRecords = New-Object System.Collections.ArrayList
$scanRoots = @($autohealRoot)
foreach ($rootFile in @('Run-AutoHeal-Cumulative-QA.ps1', 'Run-AutoHeal-Local-Dry.ps1', 'Start-AutoHeal-Cumulative-QA.cmd', 'AUTOHEAL_CUMULATIVE_QA.md')) {
    $p = Join-Path $ArtifactRoot $rootFile
    if (Test-Path -LiteralPath $p -PathType Leaf) {
        $fi = Get-Item -LiteralPath $p
        $null = $fileRecords.Add([ordered]@{ path = $rootFile; bytes = $fi.Length; sha256 = Get-Sha256Lower -Path $p })
    }
}
foreach ($file in @(Get-ChildItem -LiteralPath $autohealRoot -Recurse -File | Sort-Object FullName)) {
    $rel = $file.FullName.Substring($ArtifactRoot.Length).TrimStart('\', '/')
    if ($rel -ceq 'autoheal\manifest\AUTOHEAL_M04_MANIFEST.json') { continue }
    $null = $fileRecords.Add([ordered]@{ path = $rel; bytes = $file.Length; sha256 = Get-Sha256Lower -Path $file.FullName })
}

$manifest = [ordered]@{
    schema = 'AUTOHEAL_M04_MANIFEST_V1'
    qualification = $qualification
    source_commit = $sourceCommit
    ci_run = $ciRun
    configuration = $Configuration
    created_utc = (Get-Date).ToUniversalTime().ToString('yyyy-MM-ddTHH:mm:ssZ')
    artifact_root = $ArtifactRoot
    m05_available = $m05Available
    m05_policy = 'Mandatory; missing runner fails packaging.'
    local_dry_runner = 'autoheal/bin/rgsml_autoheal_local_dry.exe'
    cumulative_runner = 'Run-AutoHeal-Cumulative-QA.ps1'
    local_dry_wrapper = 'Run-AutoHeal-Local-Dry.ps1'
    fixtures = 'autoheal/fixtures/AUTOHEAL_M04_FIXTURES.json'
    instructions = 'autoheal/instructions/AUTOHEAL_CUMULATIVE_QA.md'
    runners = $copiedRunners
    staged_runtime_dlls = $stagedRuntime
    files = $fileRecords
}
$manifestPath = Join-Path $manifestDir 'AUTOHEAL_M04_MANIFEST.json'
$manifest | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $manifestPath -Encoding UTF8

Write-Host ("AUTOHEAL_M04_STAGE_PASS artifact_root=" + $ArtifactRoot)
Write-Host ("AUTOHEAL_M04_STAGE_RUNNERS=" + $copiedRunners.Count + " m05_available=" + $m05Available + " files=" + $fileRecords.Count)
Write-Host ("AUTOHEAL_M04_STAGE_MANIFEST=" + $manifestPath)
exit 0
