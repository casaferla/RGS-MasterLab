# AM-QA Preliminary Report 01 — intake and execution ledger
16 December 2026. Independent chat "A. Verifica AutoMatch", PO physical test, build CI560 (92ebd47), https://github.com/casaferla/RGS-MasterLab/actions/runs/49610050303. AM-QA-001–009 completed; not FQ or release authority. PO unavailable at PC for approximately 48 hours. Follow-up starts at AM-QA-010. HEAD at intake CI600 b5fc93ed76f6c68e71a90d903473d3107c919011, 375 commits ahead. CI600 green, 3 successful jobs, 5 skipped. Single-Writer chat 158; production HOLD and O2-P1 freeze unchanged. Explicit PO instruction: address the five AM-QA macro groups before resuming AutoHeal; do not wait for PO physical retest to resume AH. Do not duplicate already-fixed findings. No productive authorization.

## Findings (source: PO report)
| ID | Observation / request | Intake status |
|---|---|---|
| A1 | Spectrum/Stereo button and tooltip PREPARED versus displayed scope SOURCE; audit all user-facing role labels, preserving internal signal identity and archives. | Partial code confirmation; nomenclature audit pending |
| A2 | WIDTH: typing 9 then 0 formats 9.0 after first digit, cursor displaced; Delete yields 0.0. Natural local edits, intermediate tokens, selection, cursor, Backspace/Delete, signed values, decimal separators, paste, Ctrl+A, Enter/focus loss; all DSP regression coverage. | Shared StudioNumericField fed formatted native values per key; former focus smoke uses null model. CI601 candidate fixes shared path |
| A3 | AutoMatch Review Apply glow clipped left; match Export TP Limiter review and design system. | Visual confirmation pending |
| A4 | Remove DSP module dialog white, buttons Italian in English UI; theme all dialogs consistently with active workspace and explicit language. | Standard unthemed Qt Dialog Yes/No confirmed in DspChainSelector |
| B1 | Static PSD 72 dB relative to each signal maximum; +2 dB PEQ hard to see; common absolute scale with units/reference, normalized shape mode, SOURCE/PROCESSED/REFERENCE overlay, vertical zoom, delta ±3/6/12 dB, numerical tonal distance if available. Do not conflate PSD, filter response and normalized tonal profile. | Static PSD representation present; expansion pending |
| B2 | Stereo only Width and correlation P10/P50/P90. Request static goniometer, correlation distribution, frequency-dependent Width, Mid/Side energy and role comparison; distinguish entire PCM analysis from live audition. | Expansion and feature inventory pending |
| C | Metrics/Delta has Integrated LUFS, RMS, Sample Peak, True Peak M16, Crest Factor, Width, correlation P10/P50/P90. Inventory native PLR, LRA, momentary/short-term stats, dynamic distributions, transients, tonal distances/bands, stereo/M/S and actual score/safety features; group Loudness/Tonal/Dynamics/Stereo/Safety with role deltas. Consider current manual-edit distances/scores without new search. No synthetic measurements or unsupported feature claims. | Inventory pending |
| D1 | L3_CANONICAL_APPLY_PREFLIGHT_STALE after overnight candidate and PC hibernation; repeating search succeeded. Temporal association only, cause unknown. Audit revisions/resume/recovery; preserve stale refusal. | Causal investigation pending |
| D2 | Measurements stale warning during ordinary asynchronous update after Apply and Numerical Check Passed, later green. Distinguish BUSY, temporarily unavailable, persistent stale and actual failure. | Main simultaneously emits BUSY and warning for STALE; code confirmed |
| D3 | INPUT CHANGED after manual edit correctly invalidates verification but implies SOURCE replacement; use specific message when DSP chain changed. | Current string confirmed |
| E1 | Modified bypass MBEQ preserved and another placed downstream, prior free capacity=0, 29 active bands in added instance. Neutral preinstalled MBEQ reused; same PCM SHA256 in this case. Audit exact ownership/capacity/order; do not overwrite user settings. | Policy audit pending |
| E2 | Dynamics added Dynamic EQ downstream of MBEQ despite existing bypass DEQ, repeated isolated/sequential. Check neutral default reuse vs user-owned instances and chain order. | Policy audit pending |
| E3 | AutoMatch changes shown Manual/Manual Edit; distinguish Default, AutoMatch, Manual Edit, AutoMatch subsequently edited; preserve Undo/Redo and project persistence. | Provenance audit pending |
| E4 | Loudness adds separate Gain in CI560; check current compliance with Input Gain + Limiter Drive decision and migration. | Policy audit pending |

Positive evidence: manual Stereo Imager, Compressor, PEQ, MBEQ, Gain and Streaming TP Limiter produced plausible measured responses; Width 65% produced 0.158 vs SOURCE 0.242 and REFERENCE 0.156; Compressor responded to detector/attack/ratio/threshold; PEQ changed RMS/loudness/peak; manual edits rendered and remeasured without export. Completed AutoMatch logs passed canonical 27 bindings, proximity, M16, protected and stereo checks. No independent musical or formal mathematical certification.

Pending physical tests: 010 Undo/Redo Match and SHA256; 011 Total same song mastered reference; 012 Export TP Limiter/WAV; 013 project save/reopen; 014 three performance profiles; 015 playback/A/B/Loop Region.

## Ordered macro-lots
1. Numeric editing (A2): actual native field interaction, no partial write, exact commit and validation; audit custom paths.
2. DSP ownership/topology (E1–E4): inspect current HEAD and preserve manual intent; no redundant changes.
3. State/recovery (D1–D3): candidate safety unchanged; clear transient/persistent status and reasons.
4. Analysis (B1/B2/C): inventory existing feature provenance before exposing; distinguish new algorithms and real measurements.
5. Graphics (A1/A3/A4): consistent SOURCE labels, Review and dialogs; actual screenshots / user retest.
CI green must ratify executed scope, not merely workflow conclusion. After AM-QA macro groups, resume AH from CI600 Product native review port, with HOLD/O2-P1 unchanged. PO physical verification remains pending.

## CI601 candidate — first numeric increment
Shared StudioNumericField now buffers literal input until commit, normalizes decimal comma, handles Escape, avoids focus-only writes, invalidates on external canonical/model/field/band changes and disabled gate; native model validates before commit. Input Gain decimal comma normalized; linked Dynamic EQ stage admission returns explicit bool. Custom Gain/Transient Shaper/Streaming TP Limiter paths already had local buffering; remaining per-module integration verification is not claimed complete. New native QtTest covers real Stereo WIDTH 9→90, cursor, Delete, Backspace, incomplete sign, Escape, clipboard 85,5, focus loss and no-op focus; real PEQ and Compressor commit paths. Retained all earlier RP gates. No local Windows compilation, no PO retest; CI and remaining coverage required. No AH feature scope changes.
