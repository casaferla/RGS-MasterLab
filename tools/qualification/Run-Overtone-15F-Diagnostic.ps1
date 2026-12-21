# Local-only frozen Research15F worker. No playback, no RGS project mutation.
param(
    [string]$WorkerDirectory,
    [string]$SearchRoot = (Join-Path $env:USERPROFILE "Overtone_Pilot"),
    [Parameter(Mandatory=$true)][string]$InputWav,
    [Parameter(Mandatory=$true)][string]$OutputParent,
    [ValidatePattern('^[0-9a-f]{32}$')][string]$JobToken = ([guid]::NewGuid().ToString('N'))
)
$ErrorActionPreference='Stop'
$diagnosticClock=[Diagnostics.Stopwatch]::StartNew()
$inputPath=(Resolve-Path -LiteralPath $InputWav).Path
$parent=(Resolve-Path -LiteralPath $OutputParent).Path
$externalCancel=Join-Path $parent ('cancel-'+$JobToken+'.request')
function Test-Cancelled { return (Test-Path -LiteralPath $externalCancel) }
if(Test-Cancelled){throw 'Overtone cancelled before launch'}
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
function Test-PinnedWorker([string]$Directory) {
    foreach($file in $pins.Keys){
        if(Test-Cancelled){throw 'Overtone cancelled during runtime verification'}
        $path=Join-Path $Directory $file
        if(!(Test-Path -LiteralPath $path -PathType Leaf) -or (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -ne $pins[$file]){return $false}
    }
    return $true
}
if($WorkerDirectory){
    $worker=(Resolve-Path -LiteralPath $WorkerDirectory).Path
    if(!(Test-PinnedWorker $worker)){throw 'Unavailable or altered Research15F assets'}
} else {
    $worker=$null
    foreach($exe in @(Get-ChildItem -LiteralPath $SearchRoot -Filter 'sr15f.exe' -File -Recurse -ErrorAction SilentlyContinue | ForEach-Object {
        if(Test-Cancelled){throw 'Overtone cancelled during runtime discovery'}
        $_
    } | Sort-Object FullName)){
        if(Test-PinnedWorker $exe.Directory.FullName){$worker=$exe.Directory.FullName;break}
    }
    if(!$worker){throw 'No complete pinned Research15F runtime found; no inference performed'}
}
Write-Host "Verified runtime: $worker"
# Worker contract remains exact 48 kHz stereo float32. Optional local
# conversion is diagnostic-only; the original is never modified.
if(Test-Cancelled){throw 'Overtone cancelled before launch'}
$job=Join-Path $parent ('Overtone15F_'+$JobToken)
if(Test-Path -LiteralPath $job){throw 'Overtone job token already exists'}
New-Item -ItemType Directory -Path $job | Out-Null
$published=$false
$p=$null
# All auxiliary processes share the job cancel token and have finite lifetimes.
# Start-Process holds a real handle in Windows PowerShell 5.1; no Refresh().
function Invoke-BoundedMediaTool([string]$Executable,[string[]]$Arguments,[string]$Label,[int]$TimeoutMs) {
    $stdoutPath=Join-Path $job ($Label+'.stdout.txt')
    $stderrPath=Join-Path $job ($Label+'.stderr.txt')
    $quoted=@(foreach($a in $Arguments){
        if($a.Contains('"') -or $a.EndsWith('\')){throw 'Invalid media tool argument'}
        '"'+$a+'"'
    })
    $aux=$null
    try {
        if((Test-Cancelled) -or (Test-Path -LiteralPath (Join-Path $job 'cancel.request'))){throw "$Label cancelled before launch"}
        Write-Host "MEDIA_PHASE $Label"
        $aux=Start-Process -FilePath $Executable -ArgumentList $quoted -RedirectStandardOutput $stdoutPath -RedirectStandardError $stderrPath -PassThru -NoNewWindow
        $null=$aux.Handle
        $timer=[Diagnostics.Stopwatch]::StartNew()
        while(!$aux.WaitForExit(250)){
            if($timer.ElapsedMilliseconds -ge $TimeoutMs -or (Test-Cancelled) -or (Test-Path -LiteralPath (Join-Path $job 'cancel.request'))){throw "$Label cancelled or timed out"}
        }
        if((Test-Cancelled) -or (Test-Path -LiteralPath (Join-Path $job 'cancel.request'))){throw "$Label cancelled"}
        if($null -eq $aux.ExitCode -or $aux.ExitCode -ne 0){throw "$Label failed: $($aux.ExitCode)"}
        return (Get-Content -LiteralPath $stdoutPath -Raw)
    } finally {
        if($aux){
            if(!$aux.HasExited){$aux.Kill();$aux.WaitForExit()}
            $aux.Dispose()
        }
    }
}
function Read-WavGeometry([string]$Path,[string]$Label) {
    $json=Invoke-BoundedMediaTool $probe.Source @('-v','error','-select_streams','a','-show_entries','stream=codec_name,sample_rate,channels,duration_ts,time_base:format=format_name','-of','json',$Path) $Label 30000
    $metadata=$json | ConvertFrom-Json
    if($metadata.format.format_name -ne 'wav' -or @($metadata.streams).Count -ne 1){throw "$Label requires a WAV with exactly one audio stream"}
    $stream=$metadata.streams[0]
    $hz=[int]$stream.sample_rate
    if($hz -le 0 -or $stream.time_base -ne "1/$hz" -or [long]$stream.duration_ts -le 0){throw "$Label missing exact frame geometry"}
    return $stream
}
try {
    $sourceHash=(Get-FileHash -LiteralPath $inputPath -Algorithm SHA256).Hash
    $copied=Join-Path $job 'input.wav'
    Copy-Item -LiteralPath $inputPath -Destination $copied
    if((Get-FileHash -LiteralPath $copied -Algorithm SHA256).Hash -ne $sourceHash){throw 'Input changed during copy'}
    $adaptation='native'
    $info=$null
    $probe=Get-Command ffprobe.exe -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    $converter=Get-Command ffmpeg.exe -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    if($probe){
        $info=Read-WavGeometry $copied 'source-probe'
        if([int]$info.channels -ne 2){throw 'Overtone diagnostic supports stereo only'}
        $rate=[int]$info.sample_rate
        if($rate -notin @(44100,48000,88200,96000,176400,192000)){throw 'Unsupported source sample rate'}
        if($info.codec_name -notin @('pcm_s16le','pcm_s24le','pcm_s32le','pcm_f32le','pcm_f64le')){throw 'Unsupported WAV PCM format'}
        $duration=[long]$info.duration_ts/[double]$rate
        if($duration -gt 300 -or $duration -lt (4096.0/48000)){throw 'Overtone diagnostic duration outside worker bound'}
        if($rate -ne 48000 -or $info.codec_name -ne 'pcm_f32le'){
            if(!$converter){throw 'Local ffmpeg required for diagnostic conversion'}
            $normalized=Join-Path $job 'adapted.wav'
            $null=Invoke-BoundedMediaTool $converter.Source @('-nostdin','-v','error','-n','-i',$copied,'-map','0:a:0','-map_metadata','-1','-ar','48000','-c:a','pcm_f32le',$normalized) 'input-adaptation' 120000
            $adapted=Read-WavGeometry $normalized 'adapted-probe'
            $adaptedFrames=[long]$adapted.duration_ts
            if([int]$adapted.sample_rate -ne 48000 -or [int]$adapted.channels -ne 2 -or $adapted.codec_name -ne 'pcm_f32le' -or
                $adaptedFrames -lt 4096 -or $adaptedFrames -gt 14400000 -or
                [math]::Abs($adaptedFrames-$duration*48000) -gt 1.00001){throw 'Adapted worker geometry mismatch'}
            Remove-Item -LiteralPath $copied -Force
            Move-Item -LiteralPath $normalized -Destination $copied
            $adaptation="local_ffmpeg_$($rate)_$($info.codec_name)_to_48000_pcm_f32le"
        }
    }
    $workerInputHash=(Get-FileHash -LiteralPath $copied -Algorithm SHA256).Hash
    $workerGeometry=if($probe){Read-WavGeometry $copied 'worker-input-probe'}else{$null}
    # No PATH additions and no current-directory mutation of the host.
    $stdout=Join-Path $job 'worker.stdout.txt'
    $stderr=Join-Path $job 'worker.stderr.txt'
    Write-Host "Offline job $job - to cancel, create cancel.request in this directory."
    if(Test-Cancelled){throw 'Overtone cancelled before worker launch'}
    Write-Host 'MEDIA_PHASE inference'
    $p=Start-Process -FilePath (Join-Path $worker 'sr15f.exe') -WorkingDirectory $job -RedirectStandardOutput $stdout -RedirectStandardError $stderr -PassThru -NoNewWindow
    $null=$p.Handle
    $clock=[Diagnostics.Stopwatch]::StartNew()
    $lastProgress=''
    while(!$p.WaitForExit(1000)){
        $progress=Get-Content -LiteralPath $stdout -Tail 1 -ErrorAction SilentlyContinue
        if($progress -and $progress -ne $lastProgress){Write-Host $progress;$lastProgress=$progress}
        if($clock.ElapsedMilliseconds -ge 1200000 -or (Test-Cancelled) -or (Test-Path -LiteralPath (Join-Path $job 'cancel.request'))){
            New-Item -ItemType File -Force -Path (Join-Path $job 'cancel.request') | Out-Null
            if(!$p.WaitForExit(30000)){$p.Kill();$p.WaitForExit()}
            throw 'Overtone cancelled or timed out; no result admitted'
        }
    }
    if((Test-Cancelled) -or (Test-Path -LiteralPath (Join-Path $job 'cancel.request'))){throw 'Overtone cancelled; no result admitted'}
    if($null -eq $p.ExitCode){throw 'Missing worker exit code'}
    $log=Get-Content -LiteralPath $stdout -Raw
    if($p.ExitCode -ne 0 -or $log -notmatch '(?m)^INFERENCE ORT_1\.32\.0\s*$' -or
       $log -notmatch '(?m)^DIAGNOSTIC_COMPLETE (BYPASS|REVIEW_ONLY|REJECT_[A-Z_]+)\s*$'){
        throw "Overtone diagnostic failed or cancelled: $($p.ExitCode)"
    }
    $decisionMatch=[regex]::Match($log,'(?m)^DIAGNOSTIC_COMPLETE (BYPASS|REVIEW_ONLY|REJECT_[A-Z_]+)\s*$')
    if(!$decisionMatch.Success){throw 'Missing diagnostic decision'}
    $decision=$decisionMatch.Groups[1].Value
    if((Get-FileHash -LiteralPath $inputPath -Algorithm SHA256).Hash -ne $sourceHash){throw 'Source changed during diagnostic'}
    if(!(Test-PinnedWorker $worker)){throw 'Runtime changed during diagnostic'}
    $result=Join-Path $job 'result'
    # Never expose raw neural or effective audio to the RGS project. Only F
    # may remain as a local diagnostic, and only for REVIEW_ONLY.
    Remove-Item -LiteralPath (Join-Path $result 'diagnostic_neural.wav'),(Join-Path $result 'effective.wav') -Force
    if($decision -ne 'REVIEW_ONLY'){Remove-Item -LiteralPath (Join-Path $result 'diagnostic_F.wav') -Force}
    elseif(!(Test-Path -LiteralPath (Join-Path $result 'diagnostic_F.wav') -PathType Leaf)){throw 'Missing F candidate'}
    $provenance=@("decision=$decision","input_sha256=$sourceHash","worker_input_sha256=$workerInputHash","adaptation=$adaptation","worker_sha256=$($pins['sr15f.exe'])",'scope=offline diagnostic only','apply=NOT_AVAILABLE','physical_playback=NOT_RUN')
    if($info){
        $provenance+= @("source_rate=$rate","source_frames=$($info.duration_ts)","source_codec=$($info.codec_name)","source_channels=$($info.channels)")
    }
    if($decision -eq 'REVIEW_ONLY'){
        $candidateHash=(Get-FileHash -LiteralPath (Join-Path $result 'diagnostic_F.wav') -Algorithm SHA256).Hash
        $provenance+= "candidate_sha256=$candidateHash"
        # Frozen worker F is the full reconstructed waveform, NOT an additive stem.
        # Recover the additive delta against exactly the bytes supplied to the worker.
        $provenance+= 'worker_f_scope=full reconstructed waveform'
        if(!$probe -or !$converter -or !$workerGeometry){throw 'Review requires FFmpeg and exact worker input geometry'}
        if((Get-FileHash -LiteralPath $copied -Algorithm SHA256).Hash -ne $workerInputHash){throw 'Worker input changed during inference'}
        $nativeF=Join-Path $result 'diagnostic_F_native.wav'
        $nativeStatus='UNAVAILABLE'
        if($probe -and $converter -and $info -and $info.time_base -eq "1/$rate" -and [long]$info.duration_ts -gt 0){
            try {
                $fPath=Join-Path $result 'diagnostic_F.wav'
                $fs=Read-WavGeometry $fPath 'candidate-probe'
                $fr=[int]$fs.sample_rate
                $fn=[long]$fs.duration_ts
                $n=[long]$info.duration_ts
                if($fr -ne 48000 -or $fn -ne [long]$workerGeometry.duration_ts -or [int]$workerGeometry.sample_rate -ne 48000 -or
                   [int]$workerGeometry.channels -ne 2 -or $workerGeometry.codec_name -ne 'pcm_f32le' -or
                   $fn -lt 4096 -or $fn -gt 14400000 -or [int]$fs.channels -ne 2 -or $fs.time_base -ne "1/$fr" -or
                   $fs.codec_name -notin @('pcm_f32le','pcm_f64le') -or
                   [math]::Abs($fn/[double]$fr-$n/[double]$rate) -gt (1.0/48000+1.0/$rate)){
                    throw 'F/source duration or format mismatch'
                }
                # No gain, normalization or resampling of the source. Tail
                # trim/pad is limited by the duration check and one worker frame.
                $filter="aresample=${rate}:resampler=swr:filter_size=64:phase_shift=10:exact_rational=1:cutoff=0.95:osf=dbl,apad=whole_len=$n,atrim=end_sample=$n"
                $deltaFilter='[0:a]aformat=sample_fmts=dbl[f];[1:a]aformat=sample_fmts=dbl,volume=-1:precision=double[x];[f][x]amix=inputs=2:duration=first:dropout_transition=0:normalize=0,'+$filter+'[delta]'
                $null=Invoke-BoundedMediaTool $converter.Source @('-nostdin','-v','error','-n','-i',$fPath,'-i',$copied,'-filter_complex',$deltaFilter,'-map','[delta]','-map_metadata','-1','-c:a','pcm_f64le',$nativeF) 'candidate-adaptation' 120000
                $ni=Read-WavGeometry $nativeF 'native-candidate-probe'
                if([int]$ni.sample_rate -ne $rate -or [int]$ni.channels -ne 2 -or
                   [long]$ni.duration_ts -ne $n -or $ni.time_base -ne "1/$rate" -or $ni.codec_name -ne 'pcm_f64le'){throw 'Native F geometry mismatch'}
                if((Get-FileHash -LiteralPath $fPath -Algorithm SHA256).Hash -ne $candidateHash){throw 'F changed during adaptation'}
                $nativeHash=(Get-FileHash -LiteralPath $nativeF -Algorithm SHA256).Hash
                $provenance+= @("native_f_sha256=$nativeHash","native_f_rate=$rate","native_f_frames=$n",'native_f_scope=diagnostic additive delta (worker F minus exact worker input)')
                $nativeStatus='RATE_ADAPTED'
                # Independent numerical dry sum only: no output audio file.
                # Both inputs have the same proven native frame geometry;
                # no source SRC, gain, limiter, normalize or project mutation.
                $sumStatus='UNAVAILABLE'
                try {
                    $sumFilter='[0:a]aformat=sample_fmts=dbl[s];[1:a]aformat=sample_fmts=dbl[f];[s][f]amix=inputs=2:duration=first:dropout_transition=0:normalize=0,aformat=sample_fmts=dbl,astats=metadata=0:reset=0'
                    $sumLog=Join-Path $job 'native-sum.stderr.txt'
                    $arguments=@('-hide_banner','-nostdin','-v','info','-i',$inputPath,'-i',$nativeF,'-filter_complex',$sumFilter,'-c:a','pcm_f64le','-f','null','NUL')
                    $null=Invoke-BoundedMediaTool $converter.Source $arguments 'native-sum' 120000
                    $stats=Get-Content -LiteralPath $sumLog -Raw
                    $overall=[regex]::Split($stats,'(?m)^\[Parsed_astats_[^\r\n]+\] Overall\s*$')
                    if($overall.Count -ne 2){throw 'Missing unique overall statistics'}
                    $samples=[regex]::Match($overall[1],'(?m)Number of samples:\s*(\d+)\s*$')
                    $nans=[regex]::Match($overall[1],'(?m)Number of NaNs:\s*(0(?:\.0+)?)\s*$')
                    $infs=[regex]::Match($overall[1],'(?m)Number of Infs:\s*(0(?:\.0+)?)\s*$')
                    $peak=[regex]::Match($overall[1],'(?m)Peak level dB:\s*(-inf|-?\d+(?:\.\d+)?)\s*$')
                    if(!$samples.Success -or [long]$samples.Groups[1].Value -ne $n -or !$nans.Success -or !$infs.Success -or !$peak.Success){throw 'Missing or invalid finite sum statistics'}
                    $peakText=$peak.Groups[1].Value
                    # Sample peak only, never a true-peak or restoration pass.
                    $sumStatus='FINITE_SAMPLE_PEAK_WITHIN_FS'
                    if($peakText -ne '-inf' -and [double]::Parse($peakText,[Globalization.CultureInfo]::InvariantCulture) -ge 0){$sumStatus='REJECT_SAMPLE_PEAK_AT_OR_ABOVE_FS'}
                    if((Get-FileHash -LiteralPath $nativeF -Algorithm SHA256).Hash -ne $nativeHash){throw 'Native F changed during dry sum'}
                    $provenance+= "native_sum_sample_peak_dbfs=$peakText"
                } catch {
                    $sumStatus='UNAVAILABLE'
                    Write-Warning "Native dry sum not verified: $($_.Exception.Message)"
                }
                $provenance+= "native_sum_status=$sumStatus"
                $provenance+= 'native_sum_scope=numerical only; no audio retained; no true-peak qualification'
            } catch {
                Remove-Item -LiteralPath $nativeF -Force -ErrorAction SilentlyContinue
                Write-Warning "Native F not admitted: $($_.Exception.Message)"
            }
        }
        if($nativeStatus -eq 'RATE_ADAPTED' -and $sumStatus -eq 'REJECT_SAMPLE_PEAK_AT_OR_ABOVE_FS'){
            # A measured refusal is a completed diagnostic, not a worker crash.
            # Do not publish either waveform or any candidate digest.
            $decision='REJECT_NATIVE_SAMPLE_PEAK'
            Remove-Item -LiteralPath (Join-Path $result 'diagnostic_F.wav'),$nativeF -Force
            $provenance=@($provenance | Where-Object {$_ -notmatch '^(decision|candidate_sha256|native_f_sha256|native_f_scope|native_f_rate|native_f_frames)='})
            $provenance=@("decision=$decision")+$provenance
            $nativeStatus='REJECTED'
        } elseif($nativeStatus -ne 'RATE_ADAPTED' -or $sumStatus -ne 'FINITE_SAMPLE_PEAK_WITHIN_FS'){
            throw "Native additive delta not admitted: $nativeStatus / $sumStatus"
        }
        if((Get-FileHash -LiteralPath $copied -Algorithm SHA256).Hash -ne $workerInputHash){throw 'Worker input changed during delta adaptation'}
        $provenance+= "native_f_status=$nativeStatus"
        if((Get-FileHash -LiteralPath $inputPath -Algorithm SHA256).Hash -ne $sourceHash){throw 'Source changed during F adaptation'}
    }
    $diagnosticClock.Stop()
    $provenance+= "elapsed_ms=$($diagnosticClock.ElapsedMilliseconds)"
    $provenance | Set-Content -LiteralPath (Join-Path $result 'RGS_DIAGNOSTIC_PROVENANCE.txt') -Encoding ascii
    if((Test-Cancelled) -or (Test-Path -LiteralPath (Join-Path $job 'cancel.request'))){throw 'Overtone cancelled before publication'}
    $published=$true
    Write-Host "Diagnostic only: $decision. RGS source and project unchanged."
} finally {
    # Never release the wrapper while its worker remains active.
    if($p -and !$p.HasExited){
        New-Item -ItemType File -Force -Path (Join-Path $job 'cancel.request') | Out-Null
        if(!$p.WaitForExit(30000)){$p.Kill();$p.WaitForExit()}
    }
    Remove-Item -LiteralPath (Join-Path $job 'input.wav'),(Join-Path $job 'adapted.wav') -Force -ErrorAction SilentlyContinue
    if(!$published){
        Remove-Item -LiteralPath (Join-Path $job 'result'),(Join-Path $job 'result.staging') -Recurse -Force -ErrorAction SilentlyContinue
    }
}
