# Fast comparator contract tests. Run before starting either music replay.
$ErrorActionPreference='Stop'
$compare=Join-Path $PSScriptRoot 'compare_l3_am_parallel_replays.ps1'
$tokens=$null;$parseErrors=$null
$null=[System.Management.Automation.Language.Parser]::ParseFile($compare,[ref]$tokens,[ref]$parseErrors)
if ($parseErrors.Count -ne 0) {throw ($parseErrors | Out-String)}
$dir=Join-Path ([IO.Path]::GetTempPath()) ("am-par-comparator-"+[guid]::NewGuid())
$null=New-Item -ItemType Directory -Path $dir
try {
    $s=Join-Path $dir 'serial.txt'
    $p=Join-Path $dir 'parallel.txt'
    $hash='a'*64
    $common=@(
        'Full-track benchmark: M12 adoption and independent M13 numerical check passed; formal qualification not granted.'
        "AM-PAR processed PCM SHA256: $hash"
        'Qt native search Fs=44100: first admissible=100 ms attempted=3 completed=2 failed=1 cache hits=0 evaluator rejected=0 budget refusals=0'
        'Qt M13 independent verification elapsed=100 ms'
        'Objective winner Jtarget=5.7'
        'Achieved total: 17.7%'
        'Achieved domain 0: 4%'
        'Achieved domain 1: 7%'
        'Achieved domain 2: 3%'
        'Achieved domain 3: 56%'
        'Verified PROCESSED integrated=-11'
        'Verified PROCESSED short-term=-11'
        'Verified PROCESSED RMS=-13'
        'Verified PROCESSED crest=13'
        'Verified PROCESSED TP=-0.1'
        'Winning DSP: gain'
        'trial 1 reason=0 graph=gain J=2 profile_us prefix=0'
        'trial 2 reason=5 graph=eq profile_us prefix=0'
        'trial 3 reason=0 graph=eq J=1 profile_us prefix=0'
    )
    $serial=$common+@('AM-PAR replay mode: serial',
        'Qt physical music benchmark duration=199.184 s Fs=44100: originals=20 ms fixed=10 ms seeds=30 ms search=1000 ms attempts=3',
        'Candidate analyzer pairs with actual overlap=0 overlap_us=0',
        'Distinct candidate pairs=0 attempts=0 actual_overlaps=0 overlap_us=0 memory_samples=0 peak_ws_bytes=0 peak_pagefile_bytes=0')
    $parallel=$common+@('AM-PAR replay mode: parallel',
        'Qt physical music benchmark duration=199.184 s Fs=44100: originals=10 ms fixed=10 ms seeds=30 ms search=800 ms attempts=3',
        'Candidate analyzer pairs with actual overlap=1 overlap_us=100',
        'Distinct candidate pairs=1 attempts=2 actual_overlaps=1 overlap_us=200 memory_samples=1 peak_ws_bytes=1000 peak_pagefile_bytes=2000')
    Set-Content -LiteralPath $s -Value $serial
    Set-Content -LiteralPath $p -Value $parallel
    $result=@(& $compare -SerialReport $s -ParallelReport $p)
    if (($result -join ' ') -notmatch 'reduction_percent=20;' -or ($result -join ' ') -notmatch 'distinct candidate pairs=1 attempts=2') {throw 'Valid comparator fixture missing success metrics'}
    function Expect-Rejection([string[]]$lines,[string]$reason){
        Set-Content -LiteralPath $p -Value $lines
        $caught=$false
        try { $null=& $compare -SerialReport $s -ParallelReport $p }
        catch { $caught=$true; if ($_.Exception.Message -notlike "*$reason*"){throw} }
        if (!$caught){throw "Expected rejection: $reason"}
    }
    Expect-Rejection ($parallel -replace $hash,('b'*64)) 'mismatch: pcm'
    Expect-Rejection ($parallel -replace 'actual_overlaps=1','actual_overlaps=0') 'did not qualify all attempts'
    Expect-Rejection ($parallel -replace 'actual overlap=1','actual overlap=2') 'did not qualify all attempts'
    Expect-Rejection ($parallel -replace 'trial 3 reason=0','trial 3 reason=5') 'mismatch: trials'
    Expect-Rejection ($parallel -replace 'memory_samples=1','memory_samples=0') 'did not qualify all attempts'
    Write-Output 'AM-PAR comparator self-test PASS: valid case and five negative cases'
} finally {Remove-Item -LiteralPath $dir -Recurse -Force}
