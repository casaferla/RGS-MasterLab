# L3 integrated Windows physical acceptance — NON-FQ

This checklist is for an isolated CI artifact, never a release approval. Keep the last accepted FQ installation, original WAVs and project files untouched. Extract the entire archive into a new writable folder; run bin/RGSMasterLab.exe. Record the CI SHA, Windows version, CPU, RAM, audio device and device rate. The direct AutoMatch activation candidate uses ordinary editable streaming DSPs, including Streaming TP Limiter (P2) when installed. The standalone P2 research bundle is a separate route; do not enable it for direct AutoMatch. Use `--rgsml-automatch-legacy-amount` only for explicit historical compatibility tests.

## A. Startup and real candidate

- Verify Source/Reference loading, PREPARED and original listening. Select an appropriate source/reference pair requiring correction.
- Stop playback. Verify five round raised push buttons without a rotary pointer or editable Amount field. Press TOTAL for Joint; press one domain for Sequential. Record the active endpoint, search time, candidate evidence and any available first-admissible timing/attempt counts. Do not equate an admissible candidate with a completed winner, or a negative measured result with Apply.
- Adopt the measured winner through the real Product action. Record materialization and independent verification status verbatim. Do not claim formal QTP approval if unavailable.
- Inspect the actual ordinary DSP chain before and after Apply. All seven streaming families are eligible: Input Gain, Parametric EQ, Dynamic EQ, Compressor, Transient Shaper, Stereo/M-S Imager and P2. Distinguish added ordinary instances from changed existing instances. Check the actual five independently measured signed percentages, including the global Total; unavailable is not zero. Run a subsequent Sequential action on the accepted graph using the original PREPARED and REFERENCE, not reimported processed audio.

## B. Editor and Activity checks

- Compare docked and floating geometry at 1184 x 688 and larger; DPI 100% and 150%, one and two screens where available. Check no overlapping controls, fixed header placement, and readable numeric fields.
- Dynamic EQ: same graph/spectrum positions as Parametric EQ; editable native band values, six dynamics values, separate Dynamics and Activity windows. Compare Activity band labels/colors with the actual enabled bands.
- Transient Shaper: editable Attack/Sustain native values and integrated Activity History. All actual ordinary instances must use the normal editor with stable identity, including edit and bypass. Check P2 Drive and user-controlled Ceiling/Margin separately; the AutoMatch search must not change installed Ceiling/Margin. Historical linked projects retain their own read-only/compatibility rules; do not silently migrate them.
- Decline a Review: the accepted graph and PCM remain unchanged. Check that the retained displayed scores are the independently measured Fixed, never the rejected candidate. Cancel during search and ensure no stale Apply. With transport running, new direct searches must be refused; stop it and verify readiness returns.
- Play actual PROCESSED audio, then Pause, seek forward/back, enable Loop and observe wrap, Stop, switch PREPARED and REFERENCE, return PROCESSED. Activity must never show foreign or future PCM; unavailable/transition are legitimate gaps. Check frozen Pause and no Activity in independent audition.
- Close/reopen the editor, dock/undock, change Source/Reference, save a new project, reopen and compare native parameter identities. Exercise Undo/Redo where available. Record a screenshot or video of each failure.
- Repeat using all six supported source rates (44.1, 48, 88.2, 96, 176.4, 192 kHz); CI-controlled six-rate evidence is not physical device evidence.

## C. Output separation

- For a complete accepted candidate, check Render Master / Listen to Master and WAV export separately from AutoMatch. M17 Export TP Limiter remains terminal, not an AutoMatch control. Use new output names, never overwrite original inputs.
- Record output rate, sample format, ceiling and measured TP. If an ordinary P2 is installed, verify that it remains distinct from M17 export settings; do not use the separate research bundle for this direct Product acceptance.

## D. Full-track musical performance

The optional historical Amount benchmark is not an end-to-end benchmark of the new direct controls. Use the direct physical test instructions for current Joint/Sequential performance. For separately labelled historical research, use the optional `benchmark` directory in the standalone package (same-rate stereo WAV pair; source 240–360 seconds). From the extracted folder, run `powershell -File .\benchmark\run_l3_local_music_benchmark.ps1 -SourceWav 'C:\Music\source.wav' -ReferenceWav 'C:\Music\reference.wav' -SampleRate 48000 -ReportDirectory '.\local-benchmark-reports'`. Change the paths and rate to the actual files. The package includes the matching native test executable and the performance-evidence notes; this is not a physical-device timing certification. Keep audio local. Report wall time, first admissible latency, full search, independent M13 duration, physical evaluation ledger and numerical acceptance. A failed/no-correction result is not an accepted performance measurement. The 12-second controlled fixture does not predict music performance.

## Result

Mark each actual observation PASS / FAIL / NOT RUN with evidence; preserve any errors and exact artifact SHA. Neither a successful cold smoke nor a visually correct screenshot qualifies physical playback or formal FQ.
