# Overtone 15F — local diagnostic boundary (NON-FQ)

The 15F BOUNDED_OFFLINE_CANDIDATE_PASS research dossier is the frozen
reference; archive SHA256 2ae2ac5475f0b791085ded7122f3eed03e2bf1feed09eb63ad73de6fecaddd5e.
The real worker and models are not included in this package; their exact
local hashes are enforced by Run-Overtone-15F-Diagnostic.ps1.
This is not the final product owner integration or consent/Undo path.
The eighth Restore indicator is separate from the seven legacy indicators
and remains read-only. No Apply, preview playback or automatic restoration
is authorized by this package.

Run only for offline diagnostics with your existing qualified local worker:
```powershell
.\Run-Overtone-15F-Diagnostic.ps1 -WorkerDirectory 'C:\path\to\15F-worker' -InputWav 'C:\path\input.wav' -OutputParent 'C:\path\diagnostics'
```
Input contract is 48 kHz stereo IEEE float32 RIFF, 4096 to 14400000 frames;
no implicit adapter. Research15F uses CPU ORT 1.32.0 and ATen 2.15.0;
assets are not downloaded or redistributed. Only REVIEW_ONLY may retain
the diagnostic F; it is plausible generated high-band content, not
recovery of the original signal. BYPASS/REJECT/failure do not admit
a candidate. No RGS owner transaction has been performed. The physical
listening HOLD remains binding.

Local QA: run benchmark/Run-Local-QA.cmd from an extracted Windows artifact.
It checks packaged executable SHA, provenance and offline Qt paths, runs
existing AM-QA tests and the original Q0 cross-rate witness with the packaged
FIR root (existing authenticity checks remain unchanged). A failure, skip
or missing result is not a pass. Review logs before sharing. No private WAV
is copied by the Local QA runner. Overtone diagnostic files are local only.
