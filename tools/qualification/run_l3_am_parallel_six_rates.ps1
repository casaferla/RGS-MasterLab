# Same-executable short deterministic six-rate qualification (NOT music or WASAPI).
[CmdletBinding()]
param([Parameter(Mandatory=$true)][string]$TestExe,[Parameter(Mandatory=$true)][string]$ReportDirectory)
$ErrorActionPreference='Stop'
$exe=(Resolve-Path -LiteralPath $TestExe).Path
$dir=New-Item -ItemType Directory -Force -Path $ReportDirectory
$rates=[ordered]@{'44k1'=44100;'48k'=48000;'88k2'=88200;'96k'=96000;'176k4'=176400;'192k'=192000}
$keys=@('RGSML_L3_E2E_RATE','RGSML_L3_ALL_RATE_E2E','RGSML_L3_BENCH_SOURCE_WAV','RGSML_L3_BENCH_REFERENCE_WAV','RGSML_AM_PAR_RATE_QUALIFICATION','RGSML_AM_PAR_REPLAY_MODE','QTEST_FUNCTION_TIMEOUT')
$previous=@{}
foreach($key in $keys){$previous[$key]=[Environment]::GetEnvironmentVariable($key,'Process')}
function Read-Evidence([string]$path,[string]$mode,[int]$rate) {
    $lines=Get-Content -LiteralPath $path
    function One([string]$pattern){
        $found=@($lines | ForEach-Object {if ($_ -match $pattern){$Matches[1]}})
        if($found.Count -ne 1){throw "Missing or duplicate evidence $pattern in $path"}
        $found[0]
    }
    $null=One "AM-PAR rate fixture mode=($mode) Fs=$rate$"
    $null=One "AM-PAR rate fixture M12/M13 (PASS) Fs=$rate$"
    $hash=One 'AM-PAR processed PCM SHA256: ([a-f0-9]{64})$'
    $ledger=One ("Qt native search Fs=$rate" + ': first admissible=\d+ ms (attempted=.*)
    $evidence=One ("AM-PAR rate evidence Fs=$rate" + ' (original_pair=\d+ original_overlap_us=\d+ companion=\d+ candidate_pairs=\d+ attempts=\d+)
    if($evidence -notmatch '^original_pair=(\d+) original_overlap_us=(\d+) companion=(\d+) candidate_pairs=(\d+) attempts=(\d+)$'){throw "Invalid rate evidence"}
    $original=[int]$Matches[1];$overlap=[long]$Matches[2];$companion=[int]$Matches[3];$pairs=[int]$Matches[4];$attempts=[int]$Matches[5]
    if($attempts -le 0){throw 'No native attempts'}
    if($mode -eq 'serial' -and ($original -ne 0 -or $overlap -ne 0 -or $companion -ne 0 -or $pairs -ne 0)){throw 'Unexpected serial concurrency'}
    if($mode -eq 'parallel' -and ($original -ne 1 -or $overlap -le 0 -or $companion -le 0)){throw 'No actual parallel source or trial work'}
    $trials=@($lines | ForEach-Object {if($_ -match 'AM-PAR rate trial (trial \d+ reason=.*?) profile_us prefix='){$Matches[1].TrimEnd()}})
    if($trials.Count -ne $attempts){throw 'Incomplete trial evidence'}
    $numeric=@($lines | ForEach-Object {if($_ -match '(Achieved (?:domain \d+|total): .*|Verified PROCESSED .*|Measured ordinal=.*)$'){$Matches[1]}})
    if($numeric.Count -lt 7){throw 'Incomplete numeric evidence'}
    [pscustomobject]@{hash=$hash;ledger=$ledger;trials=$trials;numeric=$numeric;companion=$companion;pairs=$pairs}
}
try {
    Remove-Item Env:RGSML_L3_ALL_RATE_E2E,Env:RGSML_L3_BENCH_SOURCE_WAV,Env:RGSML_L3_BENCH_REFERENCE_WAV -ErrorAction SilentlyContinue
    $env:RGSML_AM_PAR_RATE_QUALIFICATION='1'
    $env:QTEST_FUNCTION_TIMEOUT='4200000'
    foreach($tag in $rates.Keys){
        $rate=$rates[$tag]
        $env:RGSML_L3_E2E_RATE=[string]$rate
        $results=@{}
        foreach($mode in @('serial','parallel')){
            $env:RGSML_AM_PAR_REPLAY_MODE=$mode
            $path=Join-Path $dir.FullName "am-par-rate-$tag-$mode.txt"
            & $exe "nativeMeasuredWinnerUsesRealQtM12AndM13:$tag" -o "$path,txt"
            $code=$LASTEXITCODE
            if($code -ne 0){if(Test-Path $path){Get-Content $path -Tail 100 | Write-Host};throw "Rate fixture failed: $tag/$mode exit=$code"}
            $results[$mode]=Read-Evidence $path $mode $rate
        }
        foreach($key in @('hash','ledger','trials','numeric')){
            $a=ConvertTo-Json -InputObject $results.serial.$key -Compress -Depth 5
            $b=ConvertTo-Json -InputObject $results.parallel.$key -Compress -Depth 5
            if($a -cne $b){throw "AM-PAR rate mismatch: $tag/$key"}
        }
        Write-Output "AM-PAR rate PASS Fs=$rate PCM SHA256=$($results.parallel.hash) companion=$($results.parallel.companion) candidate_pairs=$($results.parallel.pairs)"
    }
} finally {
    foreach($key in $keys){[Environment]::SetEnvironmentVariable($key,$previous[$key],'Process')}
}
)
    $evidence=One "AM-PAR rate evidence Fs=$rate" + ' (original_pair=\d+ original_overlap_us=\d+ companion=\d+ candidate_pairs=\d+ attempts=\d+)$'
    if($evidence -notmatch '^original_pair=(\d+) original_overlap_us=(\d+) companion=(\d+) candidate_pairs=(\d+) attempts=(\d+)$'){throw "Invalid rate evidence"}
    $original=[int]$Matches[1];$overlap=[long]$Matches[2];$companion=[int]$Matches[3];$pairs=[int]$Matches[4];$attempts=[int]$Matches[5]
    if($attempts -le 0){throw 'No native attempts'}
    if($mode -eq 'serial' -and ($original -ne 0 -or $overlap -ne 0 -or $companion -ne 0 -or $pairs -ne 0)){throw 'Unexpected serial concurrency'}
    if($mode -eq 'parallel' -and ($original -ne 1 -or $overlap -le 0 -or $companion -le 0)){throw 'No actual parallel source or trial work'}
    $trials=@($lines | ForEach-Object {if($_ -match 'AM-PAR rate trial (trial \d+ reason=.*?) profile_us prefix='){$Matches[1].TrimEnd()}})
    if($trials.Count -ne $attempts){throw 'Incomplete trial evidence'}
    $numeric=@($lines | ForEach-Object {if($_ -match '(Achieved (?:domain \d+|total): .*|Verified PROCESSED .*|Measured ordinal=.*)$'){$Matches[1]}})
    if($numeric.Count -lt 7){throw 'Incomplete numeric evidence'}
    [pscustomobject]@{hash=$hash;ledger=$ledger;trials=$trials;numeric=$numeric;companion=$companion;pairs=$pairs}
}
try {
    Remove-Item Env:RGSML_L3_ALL_RATE_E2E,Env:RGSML_L3_BENCH_SOURCE_WAV,Env:RGSML_L3_BENCH_REFERENCE_WAV -ErrorAction SilentlyContinue
    $env:RGSML_AM_PAR_RATE_QUALIFICATION='1'
    $env:QTEST_FUNCTION_TIMEOUT='4200000'
    foreach($tag in $rates.Keys){
        $rate=$rates[$tag]
        $env:RGSML_L3_E2E_RATE=[string]$rate
        $results=@{}
        foreach($mode in @('serial','parallel')){
            $env:RGSML_AM_PAR_REPLAY_MODE=$mode
            $path=Join-Path $dir.FullName "am-par-rate-$tag-$mode.txt"
            & $exe "nativeMeasuredWinnerUsesRealQtM12AndM13:$tag" -o "$path,txt"
            $code=$LASTEXITCODE
            if($code -ne 0){if(Test-Path $path){Get-Content $path -Tail 100 | Write-Host};throw "Rate fixture failed: $tag/$mode exit=$code"}
            $results[$mode]=Read-Evidence $path $mode $rate
        }
        foreach($key in @('hash','ledger','trials','numeric')){
            $a=ConvertTo-Json -InputObject $results.serial.$key -Compress -Depth 5
            $b=ConvertTo-Json -InputObject $results.parallel.$key -Compress -Depth 5
            if($a -cne $b){throw "AM-PAR rate mismatch: $tag/$key"}
        }
        Write-Output "AM-PAR rate PASS Fs=$rate PCM SHA256=$($results.parallel.hash) companion=$($results.parallel.companion) candidate_pairs=$($results.parallel.pairs)"
    }
} finally {
    foreach($key in $keys){[Environment]::SetEnvironmentVariable($key,$previous[$key],'Process')}
}
)
    if($evidence -notmatch '^original_pair=(\d+) original_overlap_us=(\d+) companion=(\d+) candidate_pairs=(\d+) attempts=(\d+)$'){throw "Invalid rate evidence"}
    $original=[int]$Matches[1];$overlap=[long]$Matches[2];$companion=[int]$Matches[3];$pairs=[int]$Matches[4];$attempts=[int]$Matches[5]
    if($attempts -le 0){throw 'No native attempts'}
    if($mode -eq 'serial' -and ($original -ne 0 -or $overlap -ne 0 -or $companion -ne 0 -or $pairs -ne 0)){throw 'Unexpected serial concurrency'}
    if($mode -eq 'parallel' -and ($original -ne 1 -or $overlap -le 0 -or $companion -le 0)){throw 'No actual parallel source or trial work'}
    $trials=@($lines | ForEach-Object {if($_ -match 'AM-PAR rate trial (trial \d+ reason=.*?) profile_us prefix='){$Matches[1].TrimEnd()}})
    if($trials.Count -ne $attempts){throw 'Incomplete trial evidence'}
    $numeric=@($lines | ForEach-Object {if($_ -match '(Achieved (?:domain \d+|total): .*|Verified PROCESSED .*|Measured ordinal=.*)$'){$Matches[1]}})
    if($numeric.Count -lt 7){throw 'Incomplete numeric evidence'}
    [pscustomobject]@{hash=$hash;ledger=$ledger;trials=$trials;numeric=$numeric;companion=$companion;pairs=$pairs}
}
try {
    Remove-Item Env:RGSML_L3_ALL_RATE_E2E,Env:RGSML_L3_BENCH_SOURCE_WAV,Env:RGSML_L3_BENCH_REFERENCE_WAV -ErrorAction SilentlyContinue
    $env:RGSML_AM_PAR_RATE_QUALIFICATION='1'
    $env:QTEST_FUNCTION_TIMEOUT='4200000'
    foreach($tag in $rates.Keys){
        $rate=$rates[$tag]
        $env:RGSML_L3_E2E_RATE=[string]$rate
        $results=@{}
        foreach($mode in @('serial','parallel')){
            $env:RGSML_AM_PAR_REPLAY_MODE=$mode
            $path=Join-Path $dir.FullName "am-par-rate-$tag-$mode.txt"
            & $exe "nativeMeasuredWinnerUsesRealQtM12AndM13:$tag" -o "$path,txt"
            $code=$LASTEXITCODE
            if($code -ne 0){if(Test-Path $path){Get-Content $path -Tail 100 | Write-Host};throw "Rate fixture failed: $tag/$mode exit=$code"}
            $results[$mode]=Read-Evidence $path $mode $rate
        }
        foreach($key in @('hash','ledger','trials','numeric')){
            $a=ConvertTo-Json -InputObject $results.serial.$key -Compress -Depth 5
            $b=ConvertTo-Json -InputObject $results.parallel.$key -Compress -Depth 5
            if($a -cne $b){throw "AM-PAR rate mismatch: $tag/$key"}
        }
        Write-Output "AM-PAR rate PASS Fs=$rate PCM SHA256=$($results.parallel.hash) companion=$($results.parallel.companion) candidate_pairs=$($results.parallel.pairs)"
    }
} finally {
    foreach($key in $keys){[Environment]::SetEnvironmentVariable($key,$previous[$key],'Process')}
}
)
    $evidence=One "AM-PAR rate evidence Fs=$rate" + ' (original_pair=\d+ original_overlap_us=\d+ companion=\d+ candidate_pairs=\d+ attempts=\d+)$'
    if($evidence -notmatch '^original_pair=(\d+) original_overlap_us=(\d+) companion=(\d+) candidate_pairs=(\d+) attempts=(\d+)$'){throw "Invalid rate evidence"}
    $original=[int]$Matches[1];$overlap=[long]$Matches[2];$companion=[int]$Matches[3];$pairs=[int]$Matches[4];$attempts=[int]$Matches[5]
    if($attempts -le 0){throw 'No native attempts'}
    if($mode -eq 'serial' -and ($original -ne 0 -or $overlap -ne 0 -or $companion -ne 0 -or $pairs -ne 0)){throw 'Unexpected serial concurrency'}
    if($mode -eq 'parallel' -and ($original -ne 1 -or $overlap -le 0 -or $companion -le 0)){throw 'No actual parallel source or trial work'}
    $trials=@($lines | ForEach-Object {if($_ -match 'AM-PAR rate trial (trial \d+ reason=.*?) profile_us prefix='){$Matches[1].TrimEnd()}})
    if($trials.Count -ne $attempts){throw 'Incomplete trial evidence'}
    $numeric=@($lines | ForEach-Object {if($_ -match '(Achieved (?:domain \d+|total): .*|Verified PROCESSED .*|Measured ordinal=.*)$'){$Matches[1]}})
    if($numeric.Count -lt 7){throw 'Incomplete numeric evidence'}
    [pscustomobject]@{hash=$hash;ledger=$ledger;trials=$trials;numeric=$numeric;companion=$companion;pairs=$pairs}
}
try {
    Remove-Item Env:RGSML_L3_ALL_RATE_E2E,Env:RGSML_L3_BENCH_SOURCE_WAV,Env:RGSML_L3_BENCH_REFERENCE_WAV -ErrorAction SilentlyContinue
    $env:RGSML_AM_PAR_RATE_QUALIFICATION='1'
    $env:QTEST_FUNCTION_TIMEOUT='4200000'
    foreach($tag in $rates.Keys){
        $rate=$rates[$tag]
        $env:RGSML_L3_E2E_RATE=[string]$rate
        $results=@{}
        foreach($mode in @('serial','parallel')){
            $env:RGSML_AM_PAR_REPLAY_MODE=$mode
            $path=Join-Path $dir.FullName "am-par-rate-$tag-$mode.txt"
            & $exe "nativeMeasuredWinnerUsesRealQtM12AndM13:$tag" -o "$path,txt"
            $code=$LASTEXITCODE
            if($code -ne 0){if(Test-Path $path){Get-Content $path -Tail 100 | Write-Host};throw "Rate fixture failed: $tag/$mode exit=$code"}
            $results[$mode]=Read-Evidence $path $mode $rate
        }
        foreach($key in @('hash','ledger','trials','numeric')){
            $a=ConvertTo-Json -InputObject $results.serial.$key -Compress -Depth 5
            $b=ConvertTo-Json -InputObject $results.parallel.$key -Compress -Depth 5
            if($a -cne $b){throw "AM-PAR rate mismatch: $tag/$key"}
        }
        Write-Output "AM-PAR rate PASS Fs=$rate PCM SHA256=$($results.parallel.hash) companion=$($results.parallel.companion) candidate_pairs=$($results.parallel.pairs)"
    }
} finally {
    foreach($key in $keys){[Environment]::SetEnvironmentVariable($key,$previous[$key],'Process')}
}
