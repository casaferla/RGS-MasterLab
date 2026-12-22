# Overtone 15F — local diagnostic boundary (NON-FQ)

The 15F BOUNDED_OFFLINE_CANDIDATE_PASS research dossier is the frozen
reference; archive SHA256 2ae2ac5475f0b791085ded7122f3eed03e2bf1feed09eb63ad73de6fecaddd5e.
The real worker and models are not included in this package; their exact
local hashes are enforced by Run-Overtone-15F-Diagnostic.ps1.
The eighth Restore button is independent from the seven legacy indicators.
Click Overtone, choose an explicit compatible local WAV and the application
invokes the packaged diagnostic launcher in a separate process. The button
breathes while running and lights on a real REVIEW_ONLY result; that state
never implies Apply. Cancel signals the job and drains the worker. Result
folder opens only the local diagnostic folder, never audio playback.
The input file, project, RAW/PREPARED and global AH are unchanged.
No productive owner integration, consent/Undo, preview playback or automatic
restoration is authorized by this package.

Run only for offline diagnostics with your existing qualified local worker:
```powershell
.\Run-Overtone-15F-Diagnostic.ps1 -WorkerDirectory 'C:\path\to\15F-worker' -InputWav 'C:\path\input.wav' -OutputParent 'C:\path\diagnostics'
```
Input contract is 48 kHz stereo IEEE float32 RIFF, 4096 to 14400000 frames;
the worker itself remains fixed at this format. If the local FFmpeg and ffprobe executables are present, the launcher may adapt a supported stereo PCM source to the worker format. The frozen worker output `diagnostic_F.wav` is the full reconstructed waveform, not an additive component. For REVIEW_ONLY the wrapper subtracts the exact hashed worker input in binary64, then rate-adapts only that delta into `diagnostic_F_native.wav`. The native source remains unmodified. The mandatory bounded numerical dry sum of source + native delta discards all audio, records finite sample peak and exact frame count, and refuses candidate admission on invalid geometry, nonfinite samples or peak at/above full scale. This is not a true-peak qualification and does not authorize use. Research15F uses CPU ORT 1.32.0 and ATen 2.15.0;
assets are not downloaded or redistributed. Only REVIEW_ONLY with the successful native delta and dry sum may retain the diagnostic waveforms. The generated high-band content is not recovery of the original signal. BYPASS/REJECT/failure do not admit a candidate. No RGS owner transaction has been performed. The physical
listening HOLD remains binding.

Local QA: run benchmark/Run-Local-QA.cmd from an extracted Windows artifact.
It checks both packaged executable SHAs, provenance and offline Qt paths,
runs existing AM-QA tests, the original Q0 cross-rate witness and native Engine
V2.1/V3/hybrid, axis selection, Pareto, bounded geometry and MBEQ checks.
The packaged FIR root and all existing authenticity checks remain unchanged. A failure, skip
or missing result is not a pass. Review logs before sharing. No private WAV
is copied by the Local QA runner. Overtone diagnostic files are local only.

CI698 candidate includes the independent launch/processing/review visual states,
negative launcher tests (missing runtime and pre-cancelled invocation), and
the cumulative Local QA runner. These are development NON-FQ checks; actual
Research15F inference still requires the user's pinned local files and WAV.
No physical listening, productive Apply, or claim of musical improvement.


Post-CI705 candidate: all local ffprobe/FFmpeg auxiliary processes use a held process handle, finite timeout (30 seconds per probe, 120 seconds per conversion/dry sum), and the same external/internal cancel token as inference. Cancellation never authorizes result publication. Probe actual WAV container, exact one-stream sample geometry, supported PCM codec, original stereo native rate and duration; independently inspect the adapted 48 kHz float32 input for exact geometry within one worker frame before inference. The UI reports the actual auxiliary phases, with no synthetic progress percentage. Source rate, frames, PCM codec and channels are included in diagnostic provenance when ffprobe is available. If absent, only the original worker's strict native input contract applies. The original source is neither overwritten nor downconverted for use by RGS. Local FFmpeg fixture checks exercised 30 rate/codec combinations, not actual Windows PowerShell or worker inference.
