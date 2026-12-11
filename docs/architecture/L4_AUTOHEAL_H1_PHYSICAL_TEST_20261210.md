# AutoHeal — Dehum H1 Windows physical diagnostic (NON-FQ)

Extract the complete installed Product artifact on Windows 10/11 x64. Close other RGS MasterLab instances and stop playback. A working default audio output is required; the fixture does not play audio.

Double-click Start-RGSMasterLab-RP-H1-Test.cmd. The installed EXE opens two temporary stereo 48 kHz PCM16 WAVs through the real checked SOURCE owner route, verifies all RAW and PREPARED samples and retained ownership across replacement, then requests an asynchronous H1 observation on the actual replacement PREPARED. The fixture uses explicitly requested 50 and 60 Hz and FFT size 65536 over its 48000 frames. These are fixture values, NOT detector defaults or a frequency-selection policy.

Required success:
- Exit code 0.
- RP_RAW_ACTUAL_FIRST=PASS and RP_RAW_ACTUAL_REPLACEMENT=PASS.
- RP_H1_ACTUAL_PREPARED=PASS and RP_H1_ACTUAL_RESOURCE_RELEASE=PASS.
- RP_H1_MEASURED_GUI_LAYOUT=PASS and minimum-autoheal-h1-measured.png in the report directory (launcher mode).
- RP_H1_BATCH: jobs=2 and reconciled completion counts. Report the actual companion_completed count, including zero; a zero value does not prove physical companion execution.

The launcher prints stdout, stderr and the report directory, which also includes artifact provenance. Return these reports verbatim if a gate refuses or fails. The resource ledger reservation is conservative; the fixture does not establish a general memory bound for long musical material. No PCM correction, audible RAW, project persistence, causal classification, automatic frequency selection or release/FQ qualification is claimed.

Alternative invocation:
`bin\RGSMasterLab.exe --rgsml-rp-raw-preview --rgsml-rp-raw-evidence --rgsml-rp-h1-evidence`

The ordinary Product default remains unchanged.

Launcher mode captures the actual measured AutoHeal readout at 1184 × 688. It checks the current numerical projection, QML text and geometry against the same immutable owner. Direct invocation without RGSML_RP_H1_PHYSICAL_SHOT_DIR does not request the screenshot.

Physical CI405 user report: RAW first/replacement PASS, H1 still measuring when screenshot taken, no batch receipt, all three final H1 checks FAIL. The evidence launcher now reports RP_H1_TIMEOUT with worker stage (0 queued, 1 entered, 2 before measure, 3 channel batch dispatch, 4 channel batch returned, 5 measure returned), counts of started/finished channel jobs, owner idle and resource baseline. On timeout, request cancellation and poll for up to another 240 ticks (nominal 30 s) before reporting drain/release. Timeout remains FAIL, no extension to measurement acceptance, no test waiver. RP_H1_FINAL exposes distinct final predicates. No root cause established until a physical repeat. If drain itself remains blocked, application teardown still waits for safe worker termination; do not treat failed drain as release.

Physical CI408 repeat: exact 941fbf6, no timeout, state 3 STALE, busy0, projection0, receipt0, idle1, outstanding2 vs transitional baseline3. RAW PASS, stderr empty. The fixture now waits on the real event loop for the replacement tap, exactly two retained RAW/PREPARED charges (same as first load), and three consecutive stable exact owner snapshots before starting H1. Bound 80 ticks; no retry of a stale measurement and no weakened freshness. RP_H1_SETTLE reports admission stabilization, RP_H1_STALE_MASK bits: 1 capture unavailable, 2 PREPARED identity, 4 selector epoch, 8 resource, 16 M18 owner epoch, 32 source generation, 64 revision, 128 geometry, 256 measurement-only mismatch. Queued reconciliation is a plausible cause, not confirmed by prior report. Physical repeat required.
