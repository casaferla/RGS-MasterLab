[CmdletBinding()]
param(
    [ValidateSet('Standard', 'Extended')][string]$Mode = 'Standard',
    [string]$OutputDirectory = '',
    [string]$ArtifactRoot = '',
    [int]$Seed = 709,
    [switch]$InjectControlledFailure
)

$ErrorActionPreference = 'Stop'
$sessionTimer = [System.Diagnostics.Stopwatch]::StartNew()
$requiredModules = @('Dehum', 'Dehiss', 'Declick', 'Decrackle', 'DC Offset', 'Declip', 'Denoise')
$allResults = New-Object System.Collections.ArrayList
$findings = New-Object System.Collections.ArrayList
$script:hasAlgorithmicFailure = $false
$script:hasInfrastructureFailure = $false

function Add-Result {
    param(
        [string]$Category,
        [string]$Check,
        [string]$Module = '',
        [string]$Status,
        [int]$ExitCode = -1,
        [string]$Detail = '',
        [long]$ElapsedMs = 0,
        [bool]$Mandatory = $true,
        [bool]$Infrastructure = $false,
        [string]$Evidence = ''
    )
    if ($Status -ceq 'FAIL') {
        if ($Infrastructure) { $script:hasInfrastructureFailure = $true }
        else { $script:hasAlgorithmicFailure = $true }
    } elseif ($Status -ceq 'UNAVAILABLE' -and $Mandatory) {
        $script:hasInfrastructureFailure = $true
    }
    $obj = [pscustomobject][ordered]@{
        category = $Category
        check = $Check
        module = $Module
        status = $Status
        mandatory = $(if ($Mandatory) { 'true' } else { 'false' })
        exit_code = $ExitCode
        elapsed_ms = $ElapsedMs
        detail = $Detail
        evidence = $Evidence
    }
    $null = $allResults.Add($obj)
    return $obj
}

function Get-Sha256Lower {
    param([string]$Path)
    return (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant()
}

function Get-FileRecord {
    param([string]$Path, [string]$Root)
    $full = [IO.Path]::GetFullPath($Path)
    $rootFull = [IO.Path]::GetFullPath($Root)
    $relative = $full
    if ($full.StartsWith($rootFull, [System.StringComparison]::OrdinalIgnoreCase)) {
        $relative = $full.Substring($rootFull.Length).TrimStart('\', '/')
    }
    $file = Get-Item -LiteralPath $full
    return [ordered]@{ path = $relative; bytes = $file.Length; sha256 = Get-Sha256Lower -Path $full }
}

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

function Invoke-External {
    param([string]$Exe, [string[]]$Arguments, [string]$StdoutPath, [string]$StderrPath)
    $timer = [System.Diagnostics.Stopwatch]::StartNew()
    $code = 127
    try {
        & $Exe @Arguments 1> $StdoutPath 2> $StderrPath
        $code = $LASTEXITCODE
    } catch {
        Add-Content -LiteralPath $StderrPath -Value ("LAUNCH_EXCEPTION=" + $_.Exception.Message)
        $code = 127
    }
    $timer.Stop()
    return [pscustomobject]@{ exit_code = [int]$code; elapsed_ms = [long]$timer.ElapsedMilliseconds }
}

$root = Resolve-ArtifactRoot -Explicit $ArtifactRoot
if (!$OutputDirectory) {
    $stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
    $OutputDirectory = Join-Path $env:TEMP ("RGSML-AutoHeal-Cumulative-QA-$Mode-$stamp-" + ([guid]::NewGuid().ToString('N').Substring(0, 8)))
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
$startedUtc = (Get-Date).ToUniversalTime().ToString('yyyy-MM-ddTHH:mm:ssZ')
$modeLower = $Mode.ToLowerInvariant()

try {
    # ------------------------------------------------------------------
    # 1. Manifest and fixture inventory integrity
    # ------------------------------------------------------------------
    $manifestPath = Join-Path $root 'autoheal\manifest\AUTOHEAL_M04_MANIFEST.json'
    $manifestObj = $null
    if (!(Test-Path -LiteralPath $manifestPath -PathType Leaf)) {
        $null = Add-Result -Category 'integrity' -Check 'manifest.integrity' -Status 'UNAVAILABLE' -Detail "Manifest missing: $manifestPath" -Mandatory $true
    } else {
        try {
            $manifestObj = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
            $manifestErrors = New-Object System.Collections.ArrayList
            if ($manifestObj.schema -cne 'AUTOHEAL_M04_MANIFEST_V1') { $null = $manifestErrors.Add('unexpected manifest schema') }
            $entryCount = 0
            foreach ($entry in @($manifestObj.files)) {
                $entryCount++
                $target = Join-Path $root ([string]$entry.path)
                if (!(Test-Path -LiteralPath $target -PathType Leaf)) {
                    $null = $manifestErrors.Add("missing:$($entry.path)")
                    continue
                }
                $item = Get-Item -LiteralPath $target
                if ($item.Length -ne [int64]$entry.bytes) { $null = $manifestErrors.Add("size:$($entry.path)") }
                $hash = Get-Sha256Lower -Path $target
                if ($hash -cne ([string]$entry.sha256).ToLowerInvariant()) { $null = $manifestErrors.Add("sha256:$($entry.path)") }
            }
            if ($entryCount -eq 0) { $null = $manifestErrors.Add('manifest has no files') }
            if ($manifestErrors.Count -eq 0) {
                $null = Add-Result -Category 'integrity' -Check 'manifest.integrity' -Status 'PASS' -ExitCode 0 -Detail "schema=AUTOHEAL_M04_MANIFEST_V1 files=$entryCount sha256=verified" -Mandatory $true -Evidence $manifestPath
            } else {
                $null = Add-Result -Category 'integrity' -Check 'manifest.integrity' -Status 'FAIL' -ExitCode 1 -Detail ("manifest integrity failure: " + ($manifestErrors -join '; ')) -Mandatory $true -Infrastructure $true -Evidence $manifestPath
            }
        } catch {
            $null = Add-Result -Category 'integrity' -Check 'manifest.integrity' -Status 'FAIL' -ExitCode 1 -Detail ("manifest parse failure: " + $_.Exception.Message) -Mandatory $true -Infrastructure $true -Evidence $manifestPath
        }
    }

    $fixturesPath = Join-Path $root 'autoheal\fixtures\AUTOHEAL_M04_FIXTURES.json'
    $fixturesObj = $null
    if (!(Test-Path -LiteralPath $fixturesPath -PathType Leaf)) {
        $null = Add-Result -Category 'integrity' -Check 'fixtures.inventory' -Status 'UNAVAILABLE' -Detail "Fixture manifest missing: $fixturesPath" -Mandatory $true
    } else {
        try {
            $fixturesObj = Get-Content -LiteralPath $fixturesPath -Raw | ConvertFrom-Json
            $missing = @()
            if ($fixturesObj.schema -cne 'AUTOHEAL_M04_FIXTURES_V1') { $missing += 'schema' }
            foreach ($m in $requiredModules) {
                if (@($fixturesObj.required_modules) -notcontains $m) { $missing += "module:$m" }
            }
            if ($missing.Count -eq 0) {
                $null = Add-Result -Category 'integrity' -Check 'fixtures.inventory' -Status 'PASS' -ExitCode 0 -Detail "schema=AUTOHEAL_M04_FIXTURES_V1 modules=7 runner=M02/M03/LocalDry" -Mandatory $true -Evidence $fixturesPath
            } else {
                $null = Add-Result -Category 'integrity' -Check 'fixtures.inventory' -Status 'FAIL' -ExitCode 1 -Detail ("fixture inventory mismatch: " + ($missing -join ',')) -Mandatory $true -Infrastructure $true -Evidence $fixturesPath
            }
        } catch {
            $null = Add-Result -Category 'integrity' -Check 'fixtures.inventory' -Status 'FAIL' -ExitCode 1 -Detail ("fixture manifest parse failure: " + $_.Exception.Message) -Mandatory $true -Infrastructure $true -Evidence $fixturesPath
        }
    }

    # ------------------------------------------------------------------
    # 2. Local Dry deterministic seven-module runner
    # ------------------------------------------------------------------
    $localDryDir = Join-Path $outFull 'local_dry'
    $null = New-Item -ItemType Directory -Force -Path $localDryDir
    $localDryExe = Join-Path $root 'autoheal\bin\rgsml_autoheal_local_dry.exe'
    $localDrySummary = $null
    if (!(Test-Path -LiteralPath $localDryExe -PathType Leaf)) {
        $null = Add-Result -Category 'local_dry' -Check 'local_dry.runner' -Status 'UNAVAILABLE' -Detail "Missing runner: $localDryExe" -Mandatory $true
        foreach ($m in $requiredModules) {
            $null = Add-Result -Category 'local_dry' -Check 'local_dry.module' -Module $m -Status 'UNAVAILABLE' -Detail 'local dry runner unavailable' -Mandatory $true
        }
    } else {
        $stdout = Join-Path $logDir 'local_dry.stdout.log'
        $stderr = Join-Path $logDir 'local_dry.stderr.log'
        $injectedEnv = $false
        if ($InjectControlledFailure) {
            $env:RGSML_AH_LOCAL_DRY_INJECT_FAILURE = '1'
            $injectedEnv = $true
        }
        try {
            $inv = Invoke-External -Exe $localDryExe -Arguments @('--mode', $modeLower, '--output-dir', $localDryDir, '--seed', [string]$Seed) -StdoutPath $stdout -StderrPath $stderr
        } finally {
            if ($injectedEnv) { Remove-Item Env:RGSML_AH_LOCAL_DRY_INJECT_FAILURE -ErrorAction SilentlyContinue }
        }
        $localDrySummaryPath = Join-Path $localDryDir 'local_dry_summary.json'
        $localDryCsvPath = Join-Path $localDryDir 'local_dry_results.csv'
        $localDryReportPath = Join-Path $localDryDir 'local_dry_report.txt'
        $missingOutputs = @()
        foreach ($f in @($localDrySummaryPath, $localDryCsvPath, $localDryReportPath)) {
            if (!(Test-Path -LiteralPath $f -PathType Leaf)) { $missingOutputs += [IO.Path]::GetFileName($f) }
        }
        if ($missingOutputs.Count -ne 0) {
            $null = Add-Result -Category 'local_dry' -Check 'local_dry.runner' -Status 'UNAVAILABLE' -ExitCode $inv.exit_code -ElapsedMs $inv.elapsed_ms -Detail ("missing outputs: " + ($missingOutputs -join ',')) -Mandatory $true -Evidence $localDryDir
        } elseif ($inv.exit_code -eq 0) {
            try {
                $localDrySummary = Get-Content -LiteralPath $localDrySummaryPath -Raw | ConvertFrom-Json
                $rows = @(Import-Csv -LiteralPath $localDryCsvPath)
                $moduleStatus = @{}
                $moduleDetails = @{}
                foreach ($m in $requiredModules) {
                    $mRows = @($rows | Where-Object { $_.module -ceq $m })
                    $mFail = @($mRows | Where-Object { $_.status -ceq 'FAIL' -or $_.status -ceq 'UNAVAILABLE' })
                    $mPass = @($mRows | Where-Object { $_.status -ceq 'PASS' })
                    $mBypass = @($mRows | Where-Object { $_.status -ceq 'BYPASS' })
                    $st = if ($mRows.Count -eq 0 -or $mFail.Count -gt 0) { 'FAIL' } elseif ($mPass.Count -gt 0) { 'PASS' } elseif ($mBypass.Count -gt 0) { 'BYPASS' } else { 'UNAVAILABLE' }
                    $moduleStatus[$m] = $st
                    $moduleDetails[$m] = "rows=$($mRows.Count) pass=$($mPass.Count) bypass=$($mBypass.Count) fail=$($mFail.Count)"
                }
                $bad = @($requiredModules | Where-Object { $moduleStatus[$_] -ne 'PASS' -and $moduleStatus[$_] -ne 'BYPASS' })
                $summaryOk = ($localDrySummary.schema -ceq 'AH_LOCAL_DRY_M04_V1') -and ($localDrySummary.overall_status -ceq 'PASS') -and ($localDrySummary.exit_code -eq 0)
                if ($summaryOk -and $bad.Count -eq 0) {
                    $null = Add-Result -Category 'local_dry' -Check 'local_dry.runner' -Status 'PASS' -ExitCode 0 -ElapsedMs $inv.elapsed_ms -Detail "mode=$modeLower checks=$($rows.Count) required_modules=7 summary=PASS" -Mandatory $true -Evidence $localDryDir
                } else {
                    $null = Add-Result -Category 'local_dry' -Check 'local_dry.runner' -Status 'FAIL' -ExitCode 1 -ElapsedMs $inv.elapsed_ms -Detail ("summary/coverage mismatch: summary_ok=$summaryOk bad_modules=" + ($bad -join ',')) -Mandatory $true -Evidence $localDryDir
                }
                foreach ($m in $requiredModules) {
                    $st = $moduleStatus[$m]
                    $null = Add-Result -Category 'local_dry' -Check 'local_dry.module' -Module $m -Status $st -ExitCode 0 -ElapsedMs $inv.elapsed_ms -Detail $moduleDetails[$m] -Mandatory $true -Evidence $localDryCsvPath
                }
            } catch {
                $null = Add-Result -Category 'local_dry' -Check 'local_dry.runner' -Status 'FAIL' -ExitCode 1 -ElapsedMs $inv.elapsed_ms -Detail ("local dry output parse failure: " + $_.Exception.Message) -Mandatory $true -Infrastructure $true -Evidence $localDryDir
            }
        } else {
            $summaryStatus = 'FAIL'
            if (Test-Path -LiteralPath $localDrySummaryPath -PathType Leaf) {
                try {
                    $localDrySummary = Get-Content -LiteralPath $localDrySummaryPath -Raw | ConvertFrom-Json
                    if ($localDrySummary.overall_status -ceq 'UNAVAILABLE') { $summaryStatus = 'UNAVAILABLE' }
                } catch { }
            }
            $isInfra = ($inv.exit_code -eq 2) -or ($summaryStatus -ceq 'UNAVAILABLE')
            $st = if ($isInfra) { 'UNAVAILABLE' } else { 'FAIL' }
            $null = Add-Result -Category 'local_dry' -Check 'local_dry.runner' -Status $st -ExitCode $inv.exit_code -ElapsedMs $inv.elapsed_ms -Detail "local dry runner exit=$($inv.exit_code) summary=$summaryStatus; see logs/local_dry.*.log" -Mandatory $true -Infrastructure $isInfra -Evidence $localDryDir
            if (Test-Path -LiteralPath $localDryCsvPath -PathType Leaf) {
                try {
                    $rows = @(Import-Csv -LiteralPath $localDryCsvPath)
                    foreach ($m in $requiredModules) {
                        $mRows = @($rows | Where-Object { $_.module -ceq $m })
                        if ($mRows.Count -eq 0) {
                            $null = Add-Result -Category 'local_dry' -Check 'local_dry.module' -Module $m -Status 'UNAVAILABLE' -ExitCode $inv.exit_code -Detail 'module absent from failed local dry output' -Mandatory $true
                        } else {
                            $mFail = @($mRows | Where-Object { $_.status -ceq 'FAIL' })
                            $stMod = if ($mFail.Count -gt 0) { 'FAIL' } elseif ($mRows[0].status -ceq 'UNAVAILABLE') { 'UNAVAILABLE' } else { 'PASS' }
                            $null = Add-Result -Category 'local_dry' -Check 'local_dry.module' -Module $m -Status $stMod -ExitCode $inv.exit_code -Detail "rows=$($mRows.Count) runner_exit=$($inv.exit_code)" -Mandatory $true -Infrastructure ($stMod -eq 'UNAVAILABLE') -Evidence $localDryCsvPath
                        }
                    }
                } catch { }
            } else {
                foreach ($m in $requiredModules) {
                    $null = Add-Result -Category 'local_dry' -Check 'local_dry.module' -Module $m -Status $st -ExitCode $inv.exit_code -Detail 'local dry runner failed before CSV output' -Mandatory $true -Infrastructure $isInfra
                }
            }
        }
    }

    # Optional legacy complete-artifact Qt Declip dry row (explicit SKIP if absent).
    $legacyScript = Join-Path $root 'benchmark\run_ah_local_candidate_evidence.ps1'
    $legacyExe = Join-Path $root 'benchmark\rgsml_project_session_tests.exe'
    $legacyQt = Join-Path $root 'bin\Qt6Core.dll'
    $legacyProv = Join-Path $root 'L3_ARTIFACT_PROVENANCE.txt'
    if ((Test-Path -LiteralPath $legacyScript -PathType Leaf) -and
        (Test-Path -LiteralPath $legacyExe -PathType Leaf) -and
        (Test-Path -LiteralPath $legacyQt -PathType Leaf) -and
        (Test-Path -LiteralPath $legacyProv -PathType Leaf)) {
        $legacyDir = Join-Path $outFull 'local_dry_qt_legacy'
        $lOut = Join-Path $logDir 'local_dry_qt_legacy.stdout.log'
        $lErr = Join-Path $logDir 'local_dry_qt_legacy.stderr.log'
        $linv = Invoke-External -Exe 'powershell.exe' -Arguments @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', $legacyScript, '-ReportDirectory', $legacyDir) -StdoutPath $lOut -StderrPath $lErr
        $legacyManifest = Join-Path $legacyDir 'manifest.json'
        $legacyOk = $false
        $legacyDetail = "exit=$($linv.exit_code)"
        if ($linv.exit_code -eq 0 -and (Test-Path -LiteralPath $legacyManifest -PathType Leaf)) {
            try {
                $lm = Get-Content -LiteralPath $legacyManifest -Raw | ConvertFrom-Json
                if ($lm.status -ceq 'OBSERVED' -or $lm.status -ceq 'UNAVAILABLE') {
                    $legacyOk = $true
                    $legacyDetail = "exit=0 status=$($lm.status); existing Qt Declip dry row"
                }
            } catch { }
        }
        if ($legacyOk) {
            $null = Add-Result -Category 'local_dry' -Check 'local_dry.qt_legacy_declip' -Module 'Declip' -Status 'PASS' -ExitCode 0 -ElapsedMs $linv.elapsed_ms -Detail $legacyDetail -Mandatory $true -Evidence $legacyDir
        } else {
            $isInfra = ($linv.exit_code -eq 2 -or $linv.exit_code -eq 127)
            $null = Add-Result -Category 'local_dry' -Check 'local_dry.qt_legacy_declip' -Module 'Declip' -Status 'FAIL' -ExitCode $linv.exit_code -ElapsedMs $linv.elapsed_ms -Detail "legacy Qt Declip dry failure: $legacyDetail" -Mandatory $true -Infrastructure $isInfra -Evidence $legacyDir
        }
    } else {
        $null = Add-Result -Category 'local_dry' -Check 'local_dry.qt_legacy_declip' -Module 'Declip' -Status 'SKIP' -Detail 'legacy complete-artifact Qt assets absent in this staging; not PASS; seven-module native Local Dry above is authoritative' -Mandatory $false
    }

    # ------------------------------------------------------------------
    # 3. M02 experimental seven-module repair bench
    # ------------------------------------------------------------------
    $m02Dir = Join-Path $outFull 'm02'
    $null = New-Item -ItemType Directory -Force -Path $m02Dir
    $m02BoundsExe = Join-Path $root 'autoheal\bin\rgsml_autoheal_m02_fixture_bounds.exe'
    if (!(Test-Path -LiteralPath $m02BoundsExe -PathType Leaf)) {
        $null = Add-Result -Category 'm02' -Check 'm02.fixture_bounds_regression' -Status 'UNAVAILABLE' -Detail "Missing regression runner: $m02BoundsExe" -Mandatory $true
    } else {
        $bOut = Join-Path $logDir 'm02_fixture_bounds.stdout.log'
        $bErr = Join-Path $logDir 'm02_fixture_bounds.stderr.log'
        $binv = Invoke-External -Exe $m02BoundsExe -Arguments @() -StdoutPath $bOut -StderrPath $bErr
        $marker = $false
        if (Test-Path -LiteralPath $bOut -PathType Leaf) {
            if (Select-String -LiteralPath $bOut -SimpleMatch 'AH_M02_FIXTURE_BOUNDS_PASS' -Quiet) { $marker = $true }
        }
        if ($binv.exit_code -eq 0 -and $marker) {
            $null = Add-Result -Category 'm02' -Check 'm02.fixture_bounds_regression' -Status 'PASS' -ExitCode 0 -ElapsedMs $binv.elapsed_ms -Detail 'AH_M02_FIXTURE_BOUNDS_PASS; dense position bounds regression' -Mandatory $true -Evidence $bOut
        } else {
            $isInfra = ($binv.exit_code -eq 2 -or $binv.exit_code -eq 127)
            $null = Add-Result -Category 'm02' -Check 'm02.fixture_bounds_regression' -Status 'FAIL' -ExitCode $binv.exit_code -ElapsedMs $binv.elapsed_ms -Detail "fixture bounds regression exit=$($binv.exit_code) marker=$marker" -Mandatory $true -Infrastructure $isInfra -Evidence $bOut
        }
    }
    $m02Exe = Join-Path $root 'autoheal\bin\rgsml_autoheal_m02_experimental.exe'
    if (!(Test-Path -LiteralPath $m02Exe -PathType Leaf)) {
        $null = Add-Result -Category 'm02' -Check 'm02.runner' -Status 'UNAVAILABLE' -Detail "Missing runner: $m02Exe" -Mandatory $true
    } else {
        $m02Out = Join-Path $logDir 'm02.stdout.log'
        $m02Err = Join-Path $logDir 'm02.stderr.log'
        $inv = Invoke-External -Exe $m02Exe -Arguments @($m02Dir) -StdoutPath $m02Out -StderrPath $m02Err
        $m02Csv = Join-Path $m02Dir 'AUTOHEAL_M02_RESULTS.csv'
        $isInfra = ($inv.exit_code -eq 2 -or $inv.exit_code -eq 127)
        if ($inv.exit_code -ne 0) {
            $st = if ($isInfra) { 'UNAVAILABLE' } else { 'FAIL' }
            $null = Add-Result -Category 'm02' -Check 'm02.runner' -Status $st -ExitCode $inv.exit_code -ElapsedMs $inv.elapsed_ms -Detail "M02 runner exit=$($inv.exit_code); see logs/m02.*.log" -Mandatory $true -Infrastructure $isInfra -Evidence $m02Dir
        }
        if (!(Test-Path -LiteralPath $m02Csv -PathType Leaf)) {
            $null = Add-Result -Category 'm02' -Check 'm02.csv' -Status 'UNAVAILABLE' -ExitCode $inv.exit_code -Detail "Missing M02 CSV output: $m02Csv" -Mandatory $true
        } else {
            try {
                $rows = @(Import-Csv -LiteralPath $m02Csv)
                $headerLine = Get-Content -LiteralPath $m02Csv -TotalCount 1
                $missingCols = @()
                $requiredCols = @('case_id','module','scenario','seed','sample_rate_hz','channels','frames','test_path','coverage_class','repair_success','false_positive','false_negative','abstained','bitexact_outside_region','notes')
                if ($null -ne $fixturesObj -and $null -ne $fixturesObj.m02 -and $null -ne $fixturesObj.m02.required_columns) {
                    $requiredCols = @($fixturesObj.m02.required_columns)
                }
                foreach ($col in $requiredCols) {
                    if ($headerLine -notmatch ('(^|,)"?' + [regex]::Escape($col) + '"?($|,)')) { $missingCols += $col }
                }
                $minRows = 80
                $expectedRows = 89
                if ($null -ne $fixturesObj -and $null -ne $fixturesObj.m02) {
                    if ($null -ne $fixturesObj.m02.minimum_rows) { $minRows = [int]$fixturesObj.m02.minimum_rows }
                    if ($null -ne $fixturesObj.m02.expected_rows) { $expectedRows = [int]$fixturesObj.m02.expected_rows }
                }
                $violations = New-Object System.Collections.ArrayList
                foreach ($r in $rows) {
                    if ($r.decision -ceq 'bench_error_harness') { $null = $violations.Add("harness:$($r.case_id)") }
                    if ($r.bitexact_outside_region -ceq '0') { $null = $violations.Add("outside:$($r.case_id)") }
                    if ($r.notes -match 'unselected_records_bitexact=0|right_channel_bitexact=0') { $null = $violations.Add("channel_or_unselected:$($r.case_id)") }
                    elseif (($r.notes -match 'left_channel_bitexact=0') -and ($r.notes -notmatch 'negative_control=1')) { $null = $violations.Add("left_channel:$($r.case_id)") }
                }
                $modulesFound = @($rows | ForEach-Object { $_.module } | Select-Object -Unique)
                $missingModules = @($requiredModules | Where-Object { $modulesFound -notcontains $_ })
                $runnerOk = ($inv.exit_code -eq 0)
                $coverageOk = ($rows.Count -ge $minRows) -and ($missingModules.Count -eq 0) -and ($missingCols.Count -eq 0)
                $invariantsOk = ($violations.Count -eq 0)
                if ($runnerOk -and $coverageOk -and $invariantsOk) {
                    $null = Add-Result -Category 'm02' -Check 'm02.runner' -Status 'PASS' -ExitCode 0 -ElapsedMs $inv.elapsed_ms -Detail "rows=$($rows.Count) expected=$expectedRows modules=7 invariants=ok" -Mandatory $true -Evidence $m02Csv
                } else {
                    $detail = "exit=$($inv.exit_code) rows=$($rows.Count) missing_modules=$($missingModules -join ',') missing_columns=$($missingCols -join ',') violations=$($violations.Count)"
                    $st = 'FAIL'
                    $null = Add-Result -Category 'm02' -Check 'm02.runner' -Status $st -ExitCode $(if ($inv.exit_code -ne 0) { $inv.exit_code } else { 1 }) -ElapsedMs $inv.elapsed_ms -Detail $detail -Mandatory $true -Infrastructure $isInfra -Evidence $m02Csv
                }
                foreach ($m in $requiredModules) {
                    $mRows = @($rows | Where-Object { $_.module -ceq $m })
                    if ($mRows.Count -eq 0) {
                        $null = Add-Result -Category 'm02' -Check 'm02.module' -Module $m -Status 'UNAVAILABLE' -Detail 'module absent from M02 CSV' -Mandatory $true
                        continue
                    }
                    $fp = @($mRows | Where-Object { $_.false_positive -ceq '1' }).Count
                    $fn = @($mRows | Where-Object { $_.false_negative -ceq '1' }).Count
                    $abst = @($mRows | Where-Object { $_.abstained -ceq '1' }).Count
                    $repOk = @($mRows | Where-Object { $_.repair_success -ceq '1' }).Count
                    $repDef = @($mRows | Where-Object { $_.repair_success -eq '0' -or $_.repair_success -eq '1' }).Count
                    $st = if ($inv.exit_code -eq 0 -and $violations.Count -eq 0) { 'PASS' } else { 'FAIL' }
                    $null = Add-Result -Category 'm02' -Check 'm02.module' -Module $m -Status $st -ExitCode $inv.exit_code -ElapsedMs $inv.elapsed_ms -Detail "rows=$($mRows.Count) fp=$fp fn=$fn abstained=$abst repair_success=$repOk/$repDef" -Mandatory $true -Evidence $m02Csv
                    $null = $findings.Add([pscustomobject][ordered]@{ source='m02'; module=$m; kind='experimental_bench_counts'; count=$mRows.Count; false_positive=$fp; false_negative=$fn; abstained=$abst; repaired=$repOk; evaluable=$repDef; detail='Synthetic experimental bench; not Product admission or real-music qualification.' })
                }
            } catch {
                $null = Add-Result -Category 'm02' -Check 'm02.csv' -Status 'FAIL' -ExitCode 1 -ElapsedMs $inv.elapsed_ms -Detail ("M02 CSV parse failure: " + $_.Exception.Message) -Mandatory $true -Infrastructure $true -Evidence $m02Csv
            }
        }
    }

    # ------------------------------------------------------------------
    # 4. M03 experimental seven-detector suite
    # ------------------------------------------------------------------
    $m03Dir = Join-Path $outFull 'm03'
    $null = New-Item -ItemType Directory -Force -Path $m03Dir
    $m03Exe = Join-Path $root 'autoheal\bin\autoheal_m03_experiment.exe'
    $m03Ind = Join-Path $root 'autoheal\bin\autoheal_m03_independent_findings.exe'
    if (!(Test-Path -LiteralPath $m03Exe -PathType Leaf)) {
        $null = Add-Result -Category 'm03' -Check 'm03.runner' -Status 'UNAVAILABLE' -Detail "Missing runner: $m03Exe" -Mandatory $true
    } else {
        $m03Csv = Join-Path $m03Dir 'AUTOHEAL_M03_RESULTS.csv'
        $m03Out = Join-Path $logDir 'm03.stdout.log'
        $m03Err = Join-Path $logDir 'm03.stderr.log'
        $inv = Invoke-External -Exe $m03Exe -Arguments @('--csv', $m03Csv) -StdoutPath $m03Out -StderrPath $m03Err
        $isInfra = ($inv.exit_code -eq 127)
        if (!(Test-Path -LiteralPath $m03Csv -PathType Leaf)) {
            $null = Add-Result -Category 'm03' -Check 'm03.runner' -Status 'UNAVAILABLE' -ExitCode $inv.exit_code -ElapsedMs $inv.elapsed_ms -Detail "Missing M03 CSV output exit=$($inv.exit_code)" -Mandatory $true -Evidence $m03Dir
        } else {
            try {
                $rows = @(Import-Csv -LiteralPath $m03Csv)
                $headerLine = Get-Content -LiteralPath $m03Csv -TotalCount 1
                $requiredCols = @('record_type','split','detector','method','scenario','truth','decision','score','note')
                if ($null -ne $fixturesObj -and $null -ne $fixturesObj.m03 -and $null -ne $fixturesObj.m03.required_columns) {
                    $requiredCols = @($fixturesObj.m03.required_columns)
                }
                $missingCols = @()
                foreach ($col in $requiredCols) {
                    if ($headerLine -notmatch ('(^|,)"?' + [regex]::Escape($col) + '"?($|,)')) { $missingCols += $col }
                }
                $detectors = @($rows | Where-Object { $_.detector } | ForEach-Object { $_.detector } | Select-Object -Unique)
                $expectedDet = @('Dehum','Dehiss','Declick','Decrackle','Denoise','DcOffset','Declip')
                if ($null -ne $fixturesObj -and $null -ne $fixturesObj.m03 -and $null -ne $fixturesObj.m03.detectors) { $expectedDet = @($fixturesObj.m03.detectors) }
                $missingDet = @($expectedDet | Where-Object { $detectors -notcontains $_ })
                $detRows = @($rows | Where-Object { $_.record_type -ceq 'edge' -and $_.scenario -ceq 'determinism_repeat' })
                $nonDet = @($detRows | Where-Object { $_.note -cne 'deterministic_bit_equal' })
                $nondeterministic = @($rows | Where-Object { $_.note -ceq 'NONDETERMINISTIC' })
                $ok = ($inv.exit_code -eq 0) -and ($missingCols.Count -eq 0) -and ($missingDet.Count -eq 0) -and ($detRows.Count -ge $expectedDet.Count) -and ($nonDet.Count -eq 0) -and ($nondeterministic.Count -eq 0)
                if ($ok) {
                    $null = Add-Result -Category 'm03' -Check 'm03.runner' -Status 'PASS' -ExitCode 0 -ElapsedMs $inv.elapsed_ms -Detail "rows=$($rows.Count) detectors=7 determinism_rows=$($detRows.Count) edge=deterministic_bit_equal" -Mandatory $true -Evidence $m03Csv
                } else {
                    $null = Add-Result -Category 'm03' -Check 'm03.runner' -Status 'FAIL' -ExitCode $(if ($inv.exit_code -ne 0) { $inv.exit_code } else { 1 }) -ElapsedMs $inv.elapsed_ms -Detail ("exit=$($inv.exit_code) missing_columns=$($missingCols -join ',') missing_detectors=$($missingDet -join ',') determinism_rows=$($detRows.Count) non_deterministic=$($nonDet.Count) nondeterministic_rows=$($nondeterministic.Count)") -Mandatory $true -Evidence $m03Csv
                }
                $mapDet = @{ 'Dehum'='Dehum'; 'Dehiss'='Dehiss'; 'Declick'='Declick'; 'Decrackle'='Decrackle'; 'Denoise'='Denoise'; 'DcOffset'='DC Offset'; 'Declip'='Declip' }
                foreach ($det in $expectedDet) {
                    $summary = @($rows | Where-Object { $_.record_type -ceq 'summary' -and $_.split -ceq 'test' -and $_.detector -ceq $det -and $_.method -ceq 'candidate' })
                    $detail = if ($summary.Count -eq 1) { "test_candidate tp=$($summary[0].tp) tn=$($summary[0].tn) fp=$($summary[0].fp) fn=$($summary[0].fn) repair_fp=$($summary[0].repair_fp)" } else { 'summary row unavailable' }
                    $moduleName = if ($mapDet.ContainsKey($det)) { $mapDet[$det] } else { $det }
                    $st = if ($ok -and $summary.Count -eq 1) { 'PASS' } else { 'FAIL' }
                    $null = Add-Result -Category 'm03' -Check 'm03.detector' -Module $moduleName -Status $st -ExitCode $inv.exit_code -ElapsedMs $inv.elapsed_ms -Detail $detail -Mandatory $true -Evidence $m03Csv
                    if ($summary.Count -eq 1) {
                        $null = $findings.Add([pscustomobject][ordered]@{ source='m03'; module=$moduleName; kind='experimental_detector_test_metrics'; count=1; false_positive=[int]$summary[0].fp; false_negative=[int]$summary[0].fn; repair_fp=[int]$summary[0].repair_fp; detail='Held-out synthetic detector metrics; experimental surrogate policy, no Product admission.' })
                    }
                }
            } catch {
                $null = Add-Result -Category 'm03' -Check 'm03.runner' -Status 'FAIL' -ExitCode 1 -ElapsedMs $inv.elapsed_ms -Detail ("M03 CSV parse failure: " + $_.Exception.Message) -Mandatory $true -Infrastructure $true -Evidence $m03Csv
            }
        }
    }
    if (Test-Path -LiteralPath $m03Ind -PathType Leaf) {
        $iOut = Join-Path $logDir 'm03_independent.stdout.log'
        $iErr = Join-Path $logDir 'm03_independent.stderr.log'
        $inv = Invoke-External -Exe $m03Ind -Arguments @() -StdoutPath $iOut -StderrPath $iErr
        $st = if ($inv.exit_code -eq 0) { 'PASS' } else { 'FAIL' }
        $null = Add-Result -Category 'm03' -Check 'm03.independent_findings' -Status $st -ExitCode $inv.exit_code -ElapsedMs $inv.elapsed_ms -Detail "independent non-FQ confounder witness exit=$($inv.exit_code)" -Mandatory $true -Infrastructure ($inv.exit_code -eq 2 -or $inv.exit_code -eq 127) -Evidence $iOut
    } else {
        $null = Add-Result -Category 'm03' -Check 'm03.independent_findings' -Status 'UNAVAILABLE' -Detail "Missing runner: $m03Ind" -Mandatory $true
    }

    # ------------------------------------------------------------------
    # 5. Mandatory M05 experiment (not a Product qualification)
    # ------------------------------------------------------------------
    $m05Exe = Join-Path $root 'autoheal\bin\rgsml_autoheal_m05_e2e.exe'
    $m05Available = $false
    if (!(Test-Path -LiteralPath $m05Exe -PathType Leaf)) {
        $m05Available = $false
        $null = Add-Result -Category 'm05' -Check 'm05.required_contract' -Status 'UNAVAILABLE' -Detail 'Mandatory M05 runner absent' -Mandatory $true
        $null = $findings.Add([pscustomobject][ordered]@{ source='m05'; module='ALL'; kind='mandatory_integration'; count=1; detail='Mandatory M05 runner absent: UNAVAILABLE, cumulative QA fails.' })
    } else {
        $m05Available = $true
        $m05Dir = Join-Path $outFull 'm05'
        $null = New-Item -ItemType Directory -Force -Path $m05Dir
        $m05Out = Join-Path $logDir 'm05.stdout.log'
        $m05Err = Join-Path $logDir 'm05.stderr.log'
        $inv = Invoke-External -Exe $m05Exe -Arguments @('--mode', $modeLower, '--output-dir', $m05Dir, '--seed', [string]$Seed) -StdoutPath $m05Out -StderrPath $m05Err
        $missing = @()
        foreach ($f in @('summary.json','results.csv','report.txt','holdout_manifest.txt')) {
            if (!(Test-Path -LiteralPath (Join-Path $m05Dir $f) -PathType Leaf)) { $missing += $f }
        }
        $summaryOk = $true
        $summaryDetail = ''
        $m05SummaryPath = Join-Path $m05Dir 'summary.json'
        if ($missing -notcontains 'summary.json') {
            try {
                $m05Summary = Get-Content -LiteralPath $m05SummaryPath -Raw | ConvertFrom-Json
                if ($m05Summary.schema -cne 'rgs.autoheal.m05.summary.v1' -or
                    $m05Summary.tool -cne 'rgsml_autoheal_m05_e2e' -or
                    $m05Summary.baseline_sha -cne '8d1330079d215b24fdfbf7bce34fc953c95da9a3' -or
                    $m05Summary.mode -cne $modeLower -or [string]$m05Summary.seed -cne [string]$Seed -or
                    $m05Summary.non_fq -isnot [bool] -or !$m05Summary.non_fq -or
                    $m05Summary.mandatory_coverage_satisfied -isnot [bool] -or !$m05Summary.mandatory_coverage_satisfied -or
                    $null -eq $m05Summary.exit_code -or $m05Summary.exit_code -ne 0 -or
                    $null -eq $m05Summary.failures -or @($m05Summary.failures).Count -ne 0) { throw 'M05 summary contract invalid' }
                if ((Get-Sha256Lower (Join-Path $m05Dir 'holdout_manifest.txt')) -cne $m05Summary.holdout_manifest_sha256) { throw 'M05 holdout hash mismatch' }
                $rows = @(Import-Csv -LiteralPath (Join-Path $m05Dir 'results.csv'))
                $cases = @($rows | Where-Object record_type -ceq 'case')
                $expectedCases = if ($modeLower -eq 'standard') {426} else {558}
                $perFamily = if ($modeLower -eq 'standard') {54} else {72}
                $families = @($requiredModules) + @('Combined')
                if ($cases.Count -ne $expectedCases -or @($cases.case_id | Sort-Object -Unique).Count -ne $expectedCases) { throw 'M05 case inventory invalid' }
                if (@($rows | Where-Object record_type -cnotin @('case','edge','threshold','summary')).Count) { throw 'M05 unknown record type' }
                $edges = @($rows | Where-Object record_type -ceq 'edge')
                if ($edges.Count -ne 56 -or @($edges | Where-Object status -cne 'PASS').Count -or
                    @($m05Summary.edge_checks).Count -ne 56 -or @($m05Summary.edge_checks | Where-Object status -cne 'PASS').Count -or
                    @($m05Summary.edge_checks.name | Sort-Object -Unique).Count -ne 56) { throw 'M05 edge coverage invalid' }
                if (@($rows | Where-Object record_type -ceq 'threshold').Count -ne 7 -or @($m05Summary.thresholds.PSObject.Properties).Count -ne 7 -or
                    @($rows | Where-Object record_type -ceq 'summary').Count -ne 24 -or @($m05Summary.metrics).Count -ne 24) { throw 'M05 summaries incomplete' }
                foreach ($r in $cases) {
                    if ($r.family -cnotin $families -or $r.split -cnotin @('development','calibration','holdout') -or
                        $r.sample_rate_hz -notin @('44100','48000','88200','96000','176400','192000') -or $r.channels -notin @('1','2') -or
                        $r.status -cnotin @('PASS','BYPASS') -or $r.decision -cnotin @('BYPASS','REVIEW_ONLY','REPAIR_CANDIDATE') -or
                        $r.finite -cne '1' -or $r.bit_exact_outside -cne '1' -or $r.bit_exact_input -cnotin @('0','1') -or
                        $r.changed_samples -notmatch '^\d+$' -or $r.clipping_introduced -notmatch '^\d+$' -or
                        $r.expected_defect -cnotin @('0','1') -or $r.repair_expected -cnotin @('0','1') -or
                        ($r.decision -cne 'REPAIR_CANDIDATE' -and ($r.bit_exact_input -cne '1' -or $r.changed_samples -cne '0'))) { throw "M05 invalid case $($r.case_id)" }
                }
                foreach ($family in $families) {
                    $fc = @($cases | Where-Object family -ceq $family)
                    if ($family -cne 'Combined' -and $fc.Count -ne $perFamily) { throw "M05 case count $family" }
                    foreach ($split in @('development','calibration','holdout')) {
                        foreach ($rate in @('44100','48000','88200','96000','176400','192000')) {
                            foreach ($channel in @('1','2')) {
                                if (!@($fc | Where-Object {$_.split -ceq $split -and $_.sample_rate_hz -ceq $rate -and $_.channels -ceq $channel}).Count) { throw "M05 coverage missing $family/$split/$rate/$channel" }
                            }
                        }
                    }
                }
                $holdout = @(Get-Content -LiteralPath (Join-Path $m05Dir 'holdout_manifest.txt'))
                $ids = @($cases | Where-Object split -ceq 'holdout' | ForEach-Object {$_.case_id} | Sort-Object)
                $manifestIds = @($holdout | Select-Object -Skip 1 | ForEach-Object {($_ -split '\|')[0]} | Sort-Object)
                if ($holdout[0] -cne 'M05_HOLDOUT_V1' -or ($ids -join '|') -cne ($manifestIds -join '|')) { throw 'M05 holdout inventory mismatch' }
                # These are descriptive evidence, not proof of Product efficacy or true peak.
                $null = $findings.Add([pscustomobject][ordered]@{source='m05';module='ALL';kind='experimental_outcomes';count=$cases.Count;detail=("repair candidates="+@($cases | Where-Object decision -ceq 'REPAIR_CANDIDATE').Count+"; review only="+@($cases | Where-Object decision -ceq 'REVIEW_ONLY').Count+"; missed expected repairs="+@($cases | Where-Object {$_.repair_expected -ceq '1' -and $_.changed_samples -ceq '0'}).Count+"; introduced flat-top clipping cases="+@($cases | Where-Object {[long]$_.clipping_introduced -gt 0}).Count+"; over-unity diagnostic cases="+@($cases | Where-Object {[long]$_.over_unity_added_samples -gt 0}).Count+"; no production admission")})

            } catch { $summaryOk = $false; $summaryDetail = $_.Exception.Message }
        }
        if ($inv.exit_code -eq 0 -and $missing.Count -eq 0 -and $summaryOk) {
            $null = Add-Result -Category 'm05' -Check 'm05.required_contract' -Module 'ALL' -Status 'PASS' -ExitCode 0 -ElapsedMs $inv.elapsed_ms -Detail "mode=$modeLower validated experimental matrix and evidence; no Product qualification" -Mandatory $true -Evidence $m05Dir
        } else {
            $isInfra = ($inv.exit_code -eq 2 -or $inv.exit_code -eq 127 -or $missing.Count -gt 0)
            $st = if ($isInfra) { 'UNAVAILABLE' } else { 'FAIL' }
            $null = Add-Result -Category 'm05' -Check 'm05.required_contract' -Module 'ALL' -Status $st -ExitCode $inv.exit_code -ElapsedMs $inv.elapsed_ms -Detail ("M05 exit=$($inv.exit_code) missing=$($missing -join ',') summary=$summaryDetail") -Mandatory $true -Infrastructure $isInfra -Evidence $m05Dir
        }
    }

    # ------------------------------------------------------------------
    # 6. Provenance, hashes, findings, summary, ZIP
    # ------------------------------------------------------------------
    $provenance = [ordered]@{
        git_available = $false
        head = $null
        branch = $null
        status_porcelain = $null
        remote_v_empty = $null
        manifest_source_commit = $null
        manifest_ci_run = $null
    }
    $gitDir = Join-Path $root '.git'
    if (Test-Path -LiteralPath $gitDir -PathType Container) {
        try {
            $provenance.git_available = $true
            $provenance.head = (git -C $root rev-parse HEAD 2>$null | Out-String).Trim()
            $provenance.branch = (git -C $root branch --show-current 2>$null | Out-String).Trim()
            $provenance.status_porcelain = @(git -C $root status --porcelain 2>$null)
            $remotes = @(git -C $root remote -v 2>$null)
            $provenance.remote_v_empty = ($remotes.Count -eq 0)
        } catch {
            $provenance.git_available = $false
        }
    }
    if ($null -ne $manifestObj) {
        if ($manifestObj.PSObject.Properties.Name -contains 'source_commit') { $provenance.manifest_source_commit = $manifestObj.source_commit }
        if ($manifestObj.PSObject.Properties.Name -contains 'ci_run') { $provenance.manifest_ci_run = $manifestObj.ci_run }
    }
    $provenance | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $outFull 'provenance.json') -Encoding UTF8

    $runnerHashes = New-Object System.Collections.ArrayList
    foreach ($name in @('rgsml_autoheal_local_dry.exe','rgsml_autoheal_m02_experimental.exe','autoheal_m03_experiment.exe','autoheal_m03_independent_findings.exe','rgsml_autoheal_m05_e2e.exe')) {
        $p = Join-Path $root ('autoheal\bin\' + $name)
        if (Test-Path -LiteralPath $p -PathType Leaf) { $null = $runnerHashes.Add((Get-FileRecord -Path $p -Root $root)) }
    }
    $dependencyRecords = New-Object System.Collections.ArrayList
    foreach ($p in @($manifestPath, $fixturesPath, (Join-Path $root 'Run-AutoHeal-Cumulative-QA.ps1'), (Join-Path $root 'Run-AutoHeal-Local-Dry.ps1'))) {
        if (Test-Path -LiteralPath $p -PathType Leaf) { $null = $dependencyRecords.Add((Get-FileRecord -Path $p -Root $root)) }
    }
    $hashesObj = [ordered]@{ runners = $runnerHashes; dependencies = $dependencyRecords }
    $hashesObj | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $outFull 'hashes.json') -Encoding UTF8

    # Static residual findings (explicitly retained; no suppression).
    $null = $findings.Add([pscustomobject][ordered]@{ source='m04'; module='ALL'; kind='residual_limit'; count=1; detail='Private M02/M03/M04 Local Dry reference paths do not establish Product admission, real-music qualification, FQ or physical acceptance.' })
    $null = $findings.Add([pscustomobject][ordered]@{ source='m04'; module='ALL'; kind='residual_limit'; count=1; detail='This report is local experimental evidence and does not qualify productive repair.' })
    if ($modeLower -eq 'standard') {
        $null = $findings.Add([pscustomobject][ordered]@{ source='m04'; module='ALL'; kind='residual_limit'; count=1; detail='Standard mode executes essential deterministic coverage; Extended mode additionally broadens rates/configurations and deterministic repeats.' })
    }
    $findings | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $outFull 'findings.json') -Encoding UTF8
    $findingLines = @()
    foreach ($f in $findings) {
        $findingLines += ("[" + $f.source + "/" + $f.module + "] " + $f.kind + ": " + $f.detail)
    }
    $findingLines | Set-Content -LiteralPath (Join-Path $outFull 'findings.txt') -Encoding UTF8

    $resultsCsvPath = Join-Path $outFull 'results.csv'
    $allResults | Export-Csv -LiteralPath $resultsCsvPath -NoTypeInformation -Encoding UTF8

    # Coverage summary.
    $localDryModuleRows = @($allResults | Where-Object { $_.category -ceq 'local_dry' -and $_.check -ceq 'local_dry.module' -and $_.module })
    $localDryCovered = @($requiredModules | Where-Object {
        $m = $_
        @($localDryModuleRows | Where-Object { $_.module -ceq $m -and ($_.status -ceq 'PASS' -or $_.status -ceq 'BYPASS') }).Count -gt 0
    })
    $m02ModuleRows = @($allResults | Where-Object { $_.category -ceq 'm02' -and $_.check -ceq 'm02.module' -and $_.module })
    $m02Covered = @($requiredModules | Where-Object {
        $m = $_
        @($m02ModuleRows | Where-Object { $_.module -ceq $m -and $_.status -ceq 'PASS' }).Count -gt 0
    })
    $m03DetectorRows = @($allResults | Where-Object { $_.category -ceq 'm03' -and $_.check -ceq 'm03.detector' -and $_.module })
    $m03Covered = @($requiredModules | Where-Object {
        $m = $_
        @($m03DetectorRows | Where-Object { $_.module -ceq $m -and $_.status -ceq 'PASS' }).Count -gt 0
    })
    $m05Passed = @($allResults | Where-Object { $_.category -ceq 'm05' -and $_.check -ceq 'm05.required_contract' -and $_.status -ceq 'PASS' }).Count -eq 1
    $mandatorySatisfied = $m05Passed -and ($script:hasAlgorithmicFailure -eq $false) -and ($script:hasInfrastructureFailure -eq $false) -and ($localDryCovered.Count -eq 7) -and ($m02Covered.Count -eq 7) -and ($m03Covered.Count -eq 7)
    $exitCode = 2
    $overall = 'UNAVAILABLE'
    if ($script:hasInfrastructureFailure) { $exitCode = 2; $overall = 'UNAVAILABLE' }
    elseif ($script:hasAlgorithmicFailure) { $exitCode = 1; $overall = 'FAIL' }
    elseif ($mandatorySatisfied) { $exitCode = 0; $overall = 'PASS' }
    else { $exitCode = 2; $overall = 'UNAVAILABLE' }

    $statusCounts = [ordered]@{ PASS = 0; FAIL = 0; BYPASS = 0; SKIP = 0; UNAVAILABLE = 0 }
    foreach ($r in $allResults) {
        if ($statusCounts.Contains($r.status)) { $statusCounts[$r.status] = [int]$statusCounts[$r.status] + 1 }
    }
    $sessionTimer.Stop()
    $finishedUtc = (Get-Date).ToUniversalTime().ToString('yyyy-MM-ddTHH:mm:ssZ')

    $zipPath = $outFull + '.zip'
    $summaryObj = [ordered]@{
        schema = 'AUTOHEAL_M04_CUMULATIVE_QA_V1'
        qualification = 'NONFQ'
        mode = $modeLower
        seed = $Seed
        inject_controlled_failure = [bool]$InjectControlledFailure
        artifact_root = $root
        output_directory = $outFull
        zip_path = $zipPath
        started_utc = $startedUtc
        finished_utc = $finishedUtc
        elapsed_seconds = [Math]::Round($sessionTimer.Elapsed.TotalSeconds, 3)
        overall_status = $overall
        exit_code = $exitCode
        mandatory_coverage_satisfied = [bool]$mandatorySatisfied
        status_counts = [pscustomobject]$statusCounts
        required_modules = $requiredModules
        coverage = [ordered]@{
            local_dry = [ordered]@{ covered = $localDryCovered; required = $requiredModules; complete = ($localDryCovered.Count -eq 7) }
            m02 = [ordered]@{ covered = $m02Covered; required = $requiredModules; complete = ($m02Covered.Count -eq 7) }
            m03 = [ordered]@{ covered = $m03Covered; required = $requiredModules; complete = ($m03Covered.Count -eq 7) }
            m05 = [ordered]@{ available = $m05Available; status = $(if ($m05Available) { 'EXECUTED_OR_ATTEMPTED' } else { 'UNAVAILABLE' }); conditional = $false; complete = $m05Passed }
        }
        provenance = [pscustomobject]$provenance
        runner_hashes = $runnerHashes
        dependency_hashes = $dependencyRecords
        results_csv = $resultsCsvPath
        report_txt = (Join-Path $outFull 'report.txt')
        findings_json = (Join-Path $outFull 'findings.json')
        logs_directory = $logDir
        findings = $findings
        results = $allResults
    }
    $summaryPath = Join-Path $outFull 'summary.json'
    $summaryObj | ConvertTo-Json -Depth 10 | Set-Content -LiteralPath $summaryPath -Encoding UTF8

    $reportLines = New-Object System.Collections.ArrayList
    $null = $reportLines.Add('AutoHeal M04 Cumulative Windows QA Report (NON-FQ)')
    $null = $reportLines.Add("schema=AUTOHEAL_M04_CUMULATIVE_QA_V1 qualification=NONFQ mode=$modeLower seed=$Seed")
    $null = $reportLines.Add("artifact_root=$root")
    $null = $reportLines.Add("output_directory=$outFull")
    $null = $reportLines.Add("overall_status=$overall exit_code=$exitCode mandatory_coverage_satisfied=$mandatorySatisfied")
    $null = $reportLines.Add("status_counts PASS=$($statusCounts.PASS) FAIL=$($statusCounts.FAIL) BYPASS=$($statusCounts.BYPASS) SKIP=$($statusCounts.SKIP) UNAVAILABLE=$($statusCounts.UNAVAILABLE)")
    $null = $reportLines.Add("coverage local_dry=$($localDryCovered.Count)/7 m02=$($m02Covered.Count)/7 m03=$($m03Covered.Count)/7 m05_available=$m05Available")
    $null = $reportLines.Add("provenance git_available=$($provenance.git_available) head=$($provenance.head) manifest_commit=$($provenance.manifest_source_commit)")
    $null = $reportLines.Add("zip_path=$zipPath")
    $null = $reportLines.Add('')
    $null = $reportLines.Add('RESULTS:')
    foreach ($r in $allResults) {
        $modulePart = if ($r.module) { " module=$($r.module)" } else { '' }
        $null = $reportLines.Add(("[{0}] {1}.{2}{3} mandatory={4} exit={5} ms={6} | {7}" -f $r.status, $r.category, $r.check, $modulePart, $r.mandatory, $r.exit_code, $r.elapsed_ms, $r.detail))
    }
    $null = $reportLines.Add('')
    $null = $reportLines.Add('FINDINGS:')
    foreach ($line in $findingLines) { $null = $reportLines.Add($line) }
    $reportLines | Set-Content -LiteralPath (Join-Path $outFull 'report.txt') -Encoding UTF8

    # Session manifest (hashes of generated files, excluding manifest itself).
    $sessionFiles = New-Object System.Collections.ArrayList
    foreach ($file in @(Get-ChildItem -LiteralPath $outFull -Recurse -File | Sort-Object FullName)) {
        if ($file.Name -ceq 'session_manifest.json') { continue }
        $null = $sessionFiles.Add((Get-FileRecord -Path $file.FullName -Root $outFull))
    }
    [ordered]@{ schema='AUTOHEAL_M04_SESSION_MANIFEST_V1'; mode=$modeLower; seed=$Seed; overall_status=$overall; exit_code=$exitCode; files=$sessionFiles } |
        ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $outFull 'session_manifest.json') -Encoding UTF8

    if (Test-Path -LiteralPath $zipPath) { Remove-Item -LiteralPath $zipPath -Force }
    Compress-Archive -Path (Join-Path $outFull '*') -DestinationPath $zipPath -CompressionLevel Optimal -Force
    if (!(Test-Path -LiteralPath $zipPath -PathType Leaf)) { throw "ZIP creation failed: $zipPath" }
    $zipHash = Get-Sha256Lower -Path $zipPath
    $zipSize = (Get-Item -LiteralPath $zipPath).Length
    $sidecar = $zipPath + '.sha256.txt'
    ("{0}  {1}" -f $zipHash, [IO.Path]::GetFileName($zipPath)) | Set-Content -LiteralPath $sidecar -Encoding ASCII

    Write-Host ("AUTOHEAL_M04_QA overall=$overall exit_code=$exitCode mode=$modeLower results=$($allResults.Count) PASS=$($statusCounts.PASS) FAIL=$($statusCounts.FAIL) BYPASS=$($statusCounts.BYPASS) SKIP=$($statusCounts.SKIP) UNAVAILABLE=$($statusCounts.UNAVAILABLE)")
    Write-Host ("AUTOHEAL_M04_QA_DIR=" + $outFull)
    Write-Host ("AUTOHEAL_M04_QA_ZIP=" + $zipPath)
    Write-Host ("AUTOHEAL_M04_QA_ZIP_BYTES=" + $zipSize)
    Write-Host ("AUTOHEAL_M04_QA_ZIP_SHA256=" + $zipHash)
    exit $exitCode
} catch {
    $errText = $_.Exception.Message + "`n" + $_.ScriptStackTrace
    try {
        $logDirErr = Join-Path $outFull 'logs'
        if (Test-Path -LiteralPath $logDirErr -PathType Container) {
            $errText | Set-Content -LiteralPath (Join-Path $logDirErr 'cumulative_qa_fatal.log') -Encoding UTF8
        }
    } catch { }
    Write-Error ("AUTOHEAL_M04_QA_FATAL: " + $_.Exception.Message)
    exit 2
}
