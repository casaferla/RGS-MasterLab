# Offline only; anchored to this packaged artifact rather than CI 668.
param([switch]$Extended)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$prov=Join-Path $root 'L3_ARTIFACT_PROVENANCE.txt'
$exe=Join-Path $PSScriptRoot 'rgsml_project_session_tests.exe'
$engineExe=Join-Path $PSScriptRoot 'rgsml_l3_m10_p2_real_native_product_tests.exe'
$bin=Join-Path $root 'bin'
$lines=Get-Content -LiteralPath $prov
if (@($lines | Where-Object {$_ -match '^commit=[0-9a-f]{40}$'}).Count -ne 1 -or
    $lines -notcontains 'qualification=NONFQ' -or $lines -notcontains 'physical_playback=NOT_RUN') {throw 'Invalid NONFQ provenance'}
$expected=(Get-Content -LiteralPath (Join-Path $PSScriptRoot 'LOCAL_QA_EXE_SHA256.txt') -Raw).Trim()
$actual=(Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash
if ($expected -notmatch '^[0-9a-fA-F]{64}$' -or $actual -ne $expected) {throw 'Packaged QA executable hash mismatch'}
$engineExpected=(Get-Content -LiteralPath (Join-Path $PSScriptRoot 'LOCAL_ENGINE_QA_EXE_SHA256.txt') -Raw).Trim()
$engineActual=(Get-FileHash -LiteralPath $engineExe -Algorithm SHA256).Hash
if ($engineExpected -notmatch '^[0-9a-fA-F]{64}$' -or $engineActual -ne $engineExpected) {throw 'Packaged Engine QA executable hash mismatch'}
$out=Join-Path ([Environment]::GetFolderPath('Desktop')) ('RGS_LOCAL_QA_'+(Get-Date -Format 'yyyyMMdd-HHmmss')+'_'+[guid]::NewGuid().ToString('N').Substring(0,8))
New-Item -ItemType Directory -Path $out | Out-Null
Copy-Item -LiteralPath $prov -Destination $out
Get-ChildItem Env: | Where-Object {$_.Name -match '^RGSML_'} | ForEach-Object {Remove-Item -LiteralPath ('Env:'+ $_.Name)}
$env:PATH="$PSScriptRoot;$bin;$env:PATH"
$env:QT_QPA_PLATFORM='offscreen'
$env:QT_QUICK_BACKEND='software'
$env:RGSML_AH_QML_WORKER_TEST='1'
if($Extended){$env:RGSML_LOCAL_ENGINE_COMPARE='1'}
$env:QTEST_FUNCTION_TIMEOUT='900000'
$env:RGSML_PLAYBACK_FIR_ROOT=Join-Path $bin 'resources\fir'
$env:RGSML_LOCAL_QA_FIR_ROOT=$env:RGSML_PLAYBACK_FIR_ROOT
$plugins=@(Get-ChildItem -LiteralPath $bin -Recurse -File -Filter 'qoffscreen.dll' | Where-Object {$_.Directory.Name -eq 'platforms'} | ForEach-Object {$_.Directory.Parent.FullName} | Sort-Object -Unique)
$qml=@(Get-ChildItem -LiteralPath $root -Recurse -Directory -Filter 'QtQuick' | Where-Object {Test-Path -LiteralPath (Join-Path $_.FullName 'qmldir')} | ForEach-Object {$_.Parent.FullName} | Sort-Object -Unique)
Remove-Item Env:QT_PLUGIN_PATH,Env:QML_IMPORT_PATH,Env:QML2_IMPORT_PATH -ErrorAction SilentlyContinue
if(!$plugins.Count -or !$qml.Count){throw 'Packaged Qt offline prerequisites missing'}
$env:QT_PLUGIN_PATH=$plugins -join ';'
$env:QML_IMPORT_PATH=$qml -join ';'
$env:QML2_IMPORT_PATH=$env:QML_IMPORT_PATH
@('scope=offline development QA only','physical playback=NOT_RUN',"test_exe_sha256=$actual","engine_test_exe_sha256=$engineActual",'platform=offscreen','quick_backend=software') | Set-Content -LiteralPath (Join-Path $out 'manifest.txt') -Encoding UTF8
$results=@()
$projectCases=@('realNumericEditorBuffersLiteralTextUntilCommit','amQaNativeAmountClearCommit','amQaDefaultDeqFullBankReuse','amQaStaleRecoveryPresentation','amQaGraphicsConvergence','amQaAnalysisRepresentation','m22LiveProductCrossRateQ0M17PreviewFullExportAndRevocation')
$engineCases=@('canonicalExperimentalNativeFourDomainWitness','canonicalBalancedResidualAttributionReconciles','canonicalBalanceRanksMeasuredTradeoffs','experimentalMeasuredParetoKeepsTradeoffsAndTies','experimentalEngineSelectionIsQualificationOnlyAndProbeGeometryIsBounded','canonicalStandaloneCoverageReservesDistinctLegalRoles','multibandV2NativeFitKnownPeq')
# Native non-Windows-owner rows are test fixtures, not a physical
# acceptance matrix. The 48k stereo local dry witness remains separate.
if($Extended){
    foreach($rate in @(44100,48000,88200,96000,176400,192000)){
        foreach($count in @(1,2)){
            $projectCases+= "rpDehumSerialProjectPreflight:$rate-$count"
        }
    }
    $projectCases+= 'rpDehumSerialProjectPreflight:48000-2-offline-track'
}
try {
    foreach($test in ($projectCases+$engineCases)){
        $testExe=if($engineCases -contains $test){$engineExe}else{$exe}
        $parts=$test.Split(':',2)
        $name=$parts[0]
        $tag=if($parts.Count -eq 2){$parts[1]}else{''}
        $fileTag=$test.Replace(':','_')
        $log=Join-Path $out ($fileTag+'.txt')
        $stdout=Join-Path $out ($fileTag+'.stdout.txt')
        $stderr=Join-Path $out ($fileTag+'.stderr.txt')
        $passPattern='(?m)^PASS\s+:.*::'+[regex]::Escape($name)+'\('
        if($tag){$passPattern+=[regex]::Escape($tag)+'\)'}
        $status='NO_LOG'; $code=-999
        Write-Host "Running $test"
        try {
            $p=Start-Process -FilePath $testExe -ArgumentList @($test,'-maxwarnings','0','-o',('"'+$log+',txt"')) -WorkingDirectory $bin -RedirectStandardOutput $stdout -RedirectStandardError $stderr -PassThru -NoNewWindow
            $null=$p.Handle
            if(!$p.WaitForExit(900000)){$p.Kill();$p.WaitForExit();$status='TIMEOUT'}
            else {
                $code=$p.ExitCode
                if($null -eq $code){throw 'Missing process exit code'}
                if(Test-Path -LiteralPath $log){
                    $body=Get-Content -LiteralPath $log -Raw
                    if($code -eq 0 -and $body -match $passPattern -and $body -match '(?m)^Totals:.* 0 failed, 0 skipped,' -and $body -notmatch '(?m)^\s*(FAIL!|QFATAL|SKIP)'){$status='PASS'}
                    elseif($body -match '(?m)^\s*SKIP\s+:'){$status='SKIP'}
                    else{$status='FAIL_OR_INCOMPLETE'}
                    if($status -eq 'PASS' -and $Extended -and $name -eq 'canonicalExperimentalNativeFourDomainWitness'){
                        foreach($arm in @('V1','V2','V2.1','V3','V2.1+V3','Balance')){
                            if($body -notmatch ('RGS_LOCAL_ENGINE_COMPARE arm='+[regex]::Escape($arm)+' terminal=')){$status='FAIL_OR_INCOMPLETE'}
                        }
                    }
                }
            }
        } catch {$_ | Out-String | Set-Content -LiteralPath (Join-Path $out ($fileTag+'.error.txt'))}
        "$test exit=$code status=$status" | Tee-Object -FilePath (Join-Path $out 'results.txt') -Append | Write-Host
        $results+= $status
    }
} finally {
    Compress-Archive -Path (Join-Path $out '*') -DestinationPath ($out+'.zip')
    Write-Host "Report: $out.zip - check for private paths before sharing."
}
if($results.Count -ne ($projectCases.Count+$engineCases.Count) -or @($results | Where-Object {$_ -ne 'PASS'}).Count){exit 1}
exit 0
