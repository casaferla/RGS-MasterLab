# Compare independent fresh-process serial/parallel replays from the same runner.
# No timing threshold: one pair cannot certify performance.
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$SerialReport,
    [Parameter(Mandatory=$true)][string]$ParallelReport
)
$ErrorActionPreference='Stop'
function Read-Replay([string]$path,[string]$mode) {
    $lines=Get-Content -LiteralPath $path
    function Require-One([string]$pattern) {
        $captures=@($lines | ForEach-Object { if ($_ -match $pattern) { $Matches[1] } })
        if ($captures.Count -ne 1) { throw "Expected exactly one $pattern in $path; got $($captures.Count)" }
        return $captures[0]
    }
    $actualMode=Require-One 'AM-PAR replay mode: (serial|parallel)$'
    if ($actualMode -ne $mode) { throw "Wrong mode $actualMode in $path" }
    $null=Require-One '(Full-track benchmark: M12 adoption and independent M13 numerical check passed; formal qualification not granted\.)$'
    $pcm=Require-One 'AM-PAR processed PCM SHA256: ([a-f0-9]{64})$'
    $timing=Require-One 'Qt physical music benchmark duration=.*? (originals=\d+ ms fixed=\d+ ms seeds=\d+ ms search=\d+ ms attempts=\d+)$'
    if ($timing -notmatch 'originals=(\d+) ms fixed=(\d+) ms seeds=(\d+) ms search=(\d+) ms attempts=(\d+)') { throw 'Timing parse failure' }
    $original=[long]$Matches[1];$fixed=[long]$Matches[2];$seed=[long]$Matches[3];$search=[long]$Matches[4];$attempts=[int]$Matches[5]
    $ledger=Require-One 'Qt native search Fs=\d+: first admissible=\d+ ms (attempted=.*)$'
    $first=[long](Require-One 'Qt native search Fs=\d+: first admissible=(\d+) ms attempted=')
    $m13=[long](Require-One 'Qt M13 independent verification elapsed=(\d+) ms$')
    $j=Require-One 'Objective winner Jtarget=(\S+)$'
    $total=Require-One 'Achieved total: (\S+)$'
    $domain=@($lines | ForEach-Object {if ($_ -match '(Achieved domain \d+: \S+)$'){$Matches[1]}})
    $levels=@($lines | ForEach-Object {if ($_ -match '(Verified PROCESSED .*)$'){$Matches[1]}})
    $winning=@($lines | ForEach-Object {if ($_ -match '(Winning (DSP:|Gain dB=|full-resource M16 linear peak=).*)$'){$Matches[1]}})
    $trials=@($lines | ForEach-Object {if ($_ -match '(trial \d+ reason=.*?) profile_us prefix='){$Matches[1].TrimEnd()}})
    if ($domain.Count -ne 4 -or $levels.Count -ne 5 -or $winning.Count -lt 1 -or $trials.Count -ne $attempts) {throw "Incomplete numeric evidence in $path"}
    $overlap=Require-One 'Candidate analyzer pairs with actual overlap=(\d+ overlap_us=\d+)
    [pscustomobject]@{mode=$mode;pcm=$pcm;ledger=$ledger;j=$j;total=$total;domain=$domain;levels=$levels;winning=$winning;trials=$trials;original_ms=$original;fixed_ms=$fixed;seed_ms=$seed;search_ms=$search;first_ms=$first;m13_ms=$m13;overlap=$overlap;candidate_pairs=$pairs;candidate_pair_attempts=$pairedAttempts;candidate_pair_overlap_us=$pairUs}
}
$a=Read-Replay $SerialReport 'serial'
$b=Read-Replay $ParallelReport 'parallel'
foreach($key in @('pcm','ledger','j','total','domain','levels','winning','trials')){
    $left=ConvertTo-Json -InputObject $a.$key -Compress -Depth 5
    $right=ConvertTo-Json -InputObject $b.$key -Compress -Depth 5
    if ($left -cne $right) { throw "AM-PAR A/B mismatch: $key" }
}
if ($a.search_ms -le 0 -or $b.search_ms -le 0) {throw 'Invalid search timing'}
$ratio=[math]::Round($a.search_ms/[double]$b.search_ms,4)
$reduction=[math]::Round(100.0*($a.search_ms-$b.search_ms)/$a.search_ms,2)
Write-Output "AM-PAR A/B equality: exact PCM SHA256=$($a.pcm); reported numerical receipts and ordered trials identical"
Write-Output "AM-PAR A/B serial: originals=$($a.original_ms) fixed=$($a.fixed_ms) seeds=$($a.seed_ms) search=$($a.search_ms) first=$($a.first_ms) M13=$($a.m13_ms) ms"
Write-Output "AM-PAR A/B parallel: originals=$($b.original_ms) fixed=$($b.fixed_ms) seeds=$($b.seed_ms) search=$($b.search_ms) first=$($b.first_ms) M13=$($b.m13_ms) ms"
Write-Output "AM-PAR A/B parallel distinct candidate pairs=$($b.candidate_pairs) attempts=$($b.candidate_pair_attempts) overlap_us=$($b.candidate_pair_overlap_us)"
Write-Output "AM-PAR A/B search speedup=$ratio reduction_percent=$reduction; single same-runner pair, no performance certification"

    $pairLine=Require-One 'Distinct candidate pairs=(\d+ attempts=\d+ actual_overlaps=\d+ overlap_us=\d+ memory_samples=\d+ peak_ws_bytes=\d+ peak_pagefile_bytes=\d+)
    [pscustomobject]@{mode=$mode;pcm=$pcm;ledger=$ledger;j=$j;total=$total;domain=$domain;levels=$levels;winning=$winning;trials=$trials;original_ms=$original;fixed_ms=$fixed;seed_ms=$seed;search_ms=$search;first_ms=$first;m13_ms=$m13;overlap=$overlap}
}
$a=Read-Replay $SerialReport 'serial'
$b=Read-Replay $ParallelReport 'parallel'
foreach($key in @('pcm','ledger','j','total','domain','levels','winning','trials')){
    $left=ConvertTo-Json -InputObject $a.$key -Compress -Depth 5
    $right=ConvertTo-Json -InputObject $b.$key -Compress -Depth 5
    if ($left -cne $right) { throw "AM-PAR A/B mismatch: $key" }
}
if ($a.search_ms -le 0 -or $b.search_ms -le 0) {throw 'Invalid search timing'}
$ratio=[math]::Round($a.search_ms/[double]$b.search_ms,4)
$reduction=[math]::Round(100.0*($a.search_ms-$b.search_ms)/$a.search_ms,2)
Write-Output "AM-PAR A/B equality: exact PCM SHA256=$($a.pcm); reported numerical receipts and ordered trials identical"
Write-Output "AM-PAR A/B serial: originals=$($a.original_ms) fixed=$($a.fixed_ms) seeds=$($a.seed_ms) search=$($a.search_ms) first=$($a.first_ms) M13=$($a.m13_ms) ms"
Write-Output "AM-PAR A/B parallel: originals=$($b.original_ms) fixed=$($b.fixed_ms) seeds=$($b.seed_ms) search=$($b.search_ms) first=$($b.first_ms) M13=$($b.m13_ms) ms"
Write-Output "AM-PAR A/B search speedup=$ratio reduction_percent=$reduction; single same-runner pair, no performance certification"

    if ($overlap -notmatch '^(\d+) overlap_us=(\d+)
    [pscustomobject]@{mode=$mode;pcm=$pcm;ledger=$ledger;j=$j;total=$total;domain=$domain;levels=$levels;winning=$winning;trials=$trials;original_ms=$original;fixed_ms=$fixed;seed_ms=$seed;search_ms=$search;first_ms=$first;m13_ms=$m13;overlap=$overlap}
}
$a=Read-Replay $SerialReport 'serial'
$b=Read-Replay $ParallelReport 'parallel'
foreach($key in @('pcm','ledger','j','total','domain','levels','winning','trials')){
    $left=ConvertTo-Json -InputObject $a.$key -Compress -Depth 5
    $right=ConvertTo-Json -InputObject $b.$key -Compress -Depth 5
    if ($left -cne $right) { throw "AM-PAR A/B mismatch: $key" }
}
if ($a.search_ms -le 0 -or $b.search_ms -le 0) {throw 'Invalid search timing'}
$ratio=[math]::Round($a.search_ms/[double]$b.search_ms,4)
$reduction=[math]::Round(100.0*($a.search_ms-$b.search_ms)/$a.search_ms,2)
Write-Output "AM-PAR A/B equality: exact PCM SHA256=$($a.pcm); reported numerical receipts and ordered trials identical"
Write-Output "AM-PAR A/B serial: originals=$($a.original_ms) fixed=$($a.fixed_ms) seeds=$($a.seed_ms) search=$($a.search_ms) first=$($a.first_ms) M13=$($a.m13_ms) ms"
Write-Output "AM-PAR A/B parallel: originals=$($b.original_ms) fixed=$($b.fixed_ms) seeds=$($b.seed_ms) search=$($b.search_ms) first=$($b.first_ms) M13=$($b.m13_ms) ms"
Write-Output "AM-PAR A/B search speedup=$ratio reduction_percent=$reduction; single same-runner pair, no performance certification"
) {throw 'Analyzer overlap parse failed'}
    $analyzerAttempts=[int]$Matches[1];$analyzerUs=[long]$Matches[2]
    if ($pairLine -notmatch '^(\d+) attempts=(\d+) actual_overlaps=(\d+) overlap_us=(\d+) memory_samples=(\d+) peak_ws_bytes=(\d+) peak_pagefile_bytes=(\d+)
    [pscustomobject]@{mode=$mode;pcm=$pcm;ledger=$ledger;j=$j;total=$total;domain=$domain;levels=$levels;winning=$winning;trials=$trials;original_ms=$original;fixed_ms=$fixed;seed_ms=$seed;search_ms=$search;first_ms=$first;m13_ms=$m13;overlap=$overlap}
}
$a=Read-Replay $SerialReport 'serial'
$b=Read-Replay $ParallelReport 'parallel'
foreach($key in @('pcm','ledger','j','total','domain','levels','winning','trials')){
    $left=ConvertTo-Json -InputObject $a.$key -Compress -Depth 5
    $right=ConvertTo-Json -InputObject $b.$key -Compress -Depth 5
    if ($left -cne $right) { throw "AM-PAR A/B mismatch: $key" }
}
if ($a.search_ms -le 0 -or $b.search_ms -le 0) {throw 'Invalid search timing'}
$ratio=[math]::Round($a.search_ms/[double]$b.search_ms,4)
$reduction=[math]::Round(100.0*($a.search_ms-$b.search_ms)/$a.search_ms,2)
Write-Output "AM-PAR A/B equality: exact PCM SHA256=$($a.pcm); reported numerical receipts and ordered trials identical"
Write-Output "AM-PAR A/B serial: originals=$($a.original_ms) fixed=$($a.fixed_ms) seeds=$($a.seed_ms) search=$($a.search_ms) first=$($a.first_ms) M13=$($a.m13_ms) ms"
Write-Output "AM-PAR A/B parallel: originals=$($b.original_ms) fixed=$($b.fixed_ms) seeds=$($b.seed_ms) search=$($b.search_ms) first=$($b.first_ms) M13=$($b.m13_ms) ms"
Write-Output "AM-PAR A/B search speedup=$ratio reduction_percent=$reduction; single same-runner pair, no performance certification"
) {throw 'Candidate pair overlap parse failed'}
    $pairs=[int]$Matches[1];$pairedAttempts=[int]$Matches[2];$actualPairs=[int]$Matches[3];$pairUs=[long]$Matches[4];$samples=[int]$Matches[5]
    if ($mode -eq 'serial' -and ($analyzerAttempts -ne 0 -or $analyzerUs -ne 0 -or $pairs -ne 0 -or $pairedAttempts -ne 0 -or $actualPairs -ne 0 -or $pairUs -ne 0)) {throw 'Serial run used concurrency'}
    if ($mode -eq 'parallel' -and ($pairs -le 0 -or $actualPairs -ne $pairs -or $pairedAttempts -ne 2*$pairs -or $samples -ne $pairs -or $pairUs -le 0 -or $analyzerAttempts -le 0 -or $analyzerUs -le 0 -or $analyzerAttempts+$pairedAttempts -ne $attempts)) {throw 'Parallel run did not qualify all attempts exactly once'}
    [pscustomobject]@{mode=$mode;pcm=$pcm;ledger=$ledger;j=$j;total=$total;domain=$domain;levels=$levels;winning=$winning;trials=$trials;original_ms=$original;fixed_ms=$fixed;seed_ms=$seed;search_ms=$search;first_ms=$first;m13_ms=$m13;overlap=$overlap}
}
$a=Read-Replay $SerialReport 'serial'
$b=Read-Replay $ParallelReport 'parallel'
foreach($key in @('pcm','ledger','j','total','domain','levels','winning','trials')){
    $left=ConvertTo-Json -InputObject $a.$key -Compress -Depth 5
    $right=ConvertTo-Json -InputObject $b.$key -Compress -Depth 5
    if ($left -cne $right) { throw "AM-PAR A/B mismatch: $key" }
}
if ($a.search_ms -le 0 -or $b.search_ms -le 0) {throw 'Invalid search timing'}
$ratio=[math]::Round($a.search_ms/[double]$b.search_ms,4)
$reduction=[math]::Round(100.0*($a.search_ms-$b.search_ms)/$a.search_ms,2)
Write-Output "AM-PAR A/B equality: exact PCM SHA256=$($a.pcm); reported numerical receipts and ordered trials identical"
Write-Output "AM-PAR A/B serial: originals=$($a.original_ms) fixed=$($a.fixed_ms) seeds=$($a.seed_ms) search=$($a.search_ms) first=$($a.first_ms) M13=$($a.m13_ms) ms"
Write-Output "AM-PAR A/B parallel: originals=$($b.original_ms) fixed=$($b.fixed_ms) seeds=$($b.seed_ms) search=$($b.search_ms) first=$($b.first_ms) M13=$($b.m13_ms) ms"
Write-Output "AM-PAR A/B search speedup=$ratio reduction_percent=$reduction; single same-runner pair, no performance certification"
