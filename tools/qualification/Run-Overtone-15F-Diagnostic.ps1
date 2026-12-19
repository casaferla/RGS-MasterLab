# Local-only frozen Research15F worker. No playback, no RGS project mutation.
param(
    [Parameter(Mandatory=$true)][string]$WorkerDirectory,
    [Parameter(Mandatory=$true)][string]$InputWav,
    [Parameter(Mandatory=$true)][string]$OutputParent
)
$ErrorActionPreference='Stop'
$worker=(Resolve-Path -LiteralPath $WorkerDirectory).Path
$inputPath=(Resolve-Path -LiteralPath $InputWav).Path
$parent=(Resolve-Path -LiteralPath $OutputParent).Path
$pins=@{
 'sr15f.exe'='a65e7816ff491410b89ac6696ca0b1a363a8a81250dc127d02f31fa92648b8dd'
 'models/net_fp32_T113.onnx'='7d149e346d3eae3620d9b37823510d92b51c25bb3369ec787bf3c40b336f2cf6'
 'models/net_fp32_T255.onnx'='126eb747f9f4e69de95c138cae8a984614eba8b63f827538db99ddb62adfec4c'
 'onnxruntime.dll'='348c3d29d6995eee37e3451825eaddb7ea7400be3afda6ca2286b12bc775f042'
 'c10.dll'='77b0b108bf6a5271630c1d3d4321a198c34d73ecc0e2839f4ac83bcffefba17b'
 'torch_cpu.dll'='809f735aa67eb79424f3dee2f4125db8d8368c9043fa43ef6b30d8a6041f949c'
 'torch.dll'='3985c715001c8d8646331ce54c6272cb643c86f1cf1b1bfde6dc00ca9d481a28'
 'libiomp5md.dll'='b0d2c2beac01b5c2d0f74912cb3e5bc50ab0b060d9d5ceb62b76fdfa690ceec5'
 'torch_global_deps.dll'='e0bd24f9b36a15af37061918b4336bda74704820040aafd9173c6ccc9e492d24'
 'shm.dll'='8487a35ecbed25156821ed931b69e457412c7689779865a49ef2c046dbc271fc'
 'uv.dll'='fa569e682fc5fb7a8eb94c6829af9f30a569748dbbc6bce39735d48bc960bcf8'
 'libiompstubs5md.dll'='28dfb02012ddfa8a9549c53209820f7d6fac56c10e94e5920851b3640f69b4ff'
}
foreach($file in $pins.Keys){
    $path=Join-Path $worker $file
    if(!(Test-Path -LiteralPath $path -PathType Leaf) -or (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -ne $pins[$file]){throw "Unavailable or altered Research15F asset: $file"}
}
# Do not convert, normalize, truncate or resample. Native worker enforces
# exact float32 stereo RIFF, 48 kHz, finite samples, and 4096..14400000 frames.
$job=Join-Path $parent ('Overtone15F_'+[guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $job | Out-Null
$published=$false
try {
    $sourceHash=(Get-FileHash -LiteralPath $inputPath -Algorithm SHA256).Hash
    $copied=Join-Path $job 'input.wav'
    Copy-Item -LiteralPath $inputPath -Destination $copied
    if((Get-FileHash -LiteralPath $copied -Algorithm SHA256).Hash -ne $sourceHash){throw 'Input changed during copy'}
    # No PATH additions and no current-directory mutation of the host.
    $stdout=Join-Path $job 'worker.stdout.txt'
    $stderr=Join-Path $job 'worker.stderr.txt'
    Write-Host "Offline job $job — to cancel, create cancel.request in this directory."
    $p=Start-Process -FilePath (Join-Path $worker 'sr15f.exe') -WorkingDirectory $job -RedirectStandardOutput $stdout -RedirectStandardError $stderr -PassThru -NoNewWindow
    if(!$p.WaitForExit(1200000)){
        New-Item -ItemType File -Force -Path (Join-Path $job 'cancel.request') | Out-Null
        if(!$p.WaitForExit(30000)){$p.Kill();$p.WaitForExit()}
        throw 'Overtone timed out; no result admitted'
    }
    $p.Refresh()
    $log=Get-Content -LiteralPath $stdout -Raw
    if($p.ExitCode -ne 0 -or $log -notmatch '(?m)^INFERENCE ORT_1\.32\.0\s*$' -or
       $log -notmatch '(?m)^DIAGNOSTIC_COMPLETE (BYPASS|REVIEW_ONLY|REJECT_[A-Z_]+)\s*$'){
        throw "Overtone diagnostic failed or cancelled: $($p.ExitCode)"
    }
    $decisionMatch=[regex]::Match($log,'(?m)^DIAGNOSTIC_COMPLETE (BYPASS|REVIEW_ONLY|REJECT_[A-Z_]+)\s*
    if((Get-FileHash -LiteralPath $inputPath -Algorithm SHA256).Hash -ne $sourceHash){throw 'Source changed during diagnostic'}
    $result=Join-Path $job 'result'
    # Never expose raw neural or effective audio to the RGS project. Only F
    # may remain as a local diagnostic, and only for REVIEW_ONLY.
    Remove-Item -LiteralPath (Join-Path $result 'diagnostic_neural.wav'),(Join-Path $result 'effective.wav') -Force
    if($decision -ne 'REVIEW_ONLY'){Remove-Item -LiteralPath (Join-Path $result 'diagnostic_F.wav') -Force}
    elseif(!(Test-Path -LiteralPath (Join-Path $result 'diagnostic_F.wav') -PathType Leaf)){throw 'Missing F candidate'}
    @("decision=$decision","input_sha256=$sourceHash","worker_sha256=$($pins['sr15f.exe'])",'scope=offline diagnostic only','apply=NOT_AVAILABLE','physical_playback=NOT_RUN') |
        Set-Content -LiteralPath (Join-Path $result 'RGS_DIAGNOSTIC_PROVENANCE.txt') -Encoding ascii
    $published=$true
    Write-Host "Diagnostic only: $decision. RGS source and project unchanged."
} finally {
    Remove-Item -LiteralPath (Join-Path $job 'input.wav') -Force -ErrorAction SilentlyContinue
    if(!$published){
        Remove-Item -LiteralPath (Join-Path $job 'result'),(Join-Path $job 'result.staging') -Recurse -Force -ErrorAction SilentlyContinue
    }
}
)
    if(!$decisionMatch.Success){throw 'Missing diagnostic decision'}
    $decision=$decisionMatch.Groups[1].Value
    if((Get-FileHash -LiteralPath $inputPath -Algorithm SHA256).Hash -ne $sourceHash){throw 'Source changed during diagnostic'}
    $result=Join-Path $job 'result'
    # Never expose raw neural or effective audio to the RGS project. Only F
    # may remain as a local diagnostic, and only for REVIEW_ONLY.
    Remove-Item -LiteralPath (Join-Path $result 'diagnostic_neural.wav'),(Join-Path $result 'effective.wav') -Force
    if($decision -ne 'REVIEW_ONLY'){Remove-Item -LiteralPath (Join-Path $result 'diagnostic_F.wav') -Force}
    elseif(!(Test-Path -LiteralPath (Join-Path $result 'diagnostic_F.wav') -PathType Leaf)){throw 'Missing F candidate'}
    @("decision=$decision","input_sha256=$sourceHash","worker_sha256=$($pins['sr15f.exe'])",'scope=offline diagnostic only','apply=NOT_AVAILABLE','physical_playback=NOT_RUN') |
        Set-Content -LiteralPath (Join-Path $result 'RGS_DIAGNOSTIC_PROVENANCE.txt') -Encoding ascii
    $published=$true
    Write-Host "Diagnostic only: $decision. RGS source and project unchanged."
} finally {
    Remove-Item -LiteralPath (Join-Path $job 'input.wav') -Force -ErrorAction SilentlyContinue
    if(!$published){
        Remove-Item -LiteralPath (Join-Path $job 'result'),(Join-Path $job 'result.staging') -Recurse -Force -ErrorAction SilentlyContinue
    }
}
