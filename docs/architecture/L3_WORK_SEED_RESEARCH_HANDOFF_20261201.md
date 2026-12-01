# AutoMatch L3 — independent Work research handoff, 2026-12-01

Source: PO-provided RGS_MasterLab_AutoMatch_L3_Dossier.md, independent detached analysis of da12da117659925053451c72b369afb5e71c342f and Music Replay 122/123. Work reported no remote writes. Its separate prototype ZIP was subsequently supplied to the operational writer and independently inspected.

## Observed versus proposed

CI 123 passed both jobs. At cap 16 (including independent fresh), standard used 13 actual attempts, Peak Repair 16. Fresh achieved T/D/S/L/Total: standard 4.188/0.573/-0.520/5.637/2.469%; repair 3.900/-0.489/5.102/21.886/7.600%. Repair selected the admitted parent 4 at +1.62205 dB Input Gain. Compressor and Transient Shaper remain bypassed. Historical legacy 17.73% is not an equal-budget comparison.

Work's held-out spectral proxy RMSE fell from 2.617 to 1.872 dB (28.5%); this is not native Tonal Achieved, and does not attest M11 or M16. Static dynamics proxy 400 ms 0.303 to 0.298 dB; reference span exceeds prepared at 400 ms and 3 s. Do not equate stronger compression with improved dynamics. Reported 103 Python tests are for the detached research checkout, not the current writer.

## Operational order

- CI 124 is immutable at 5ec187326e95a5b19be736828dd452be293b1cf4. Its focused peak-repair / coupled IDIR experiment remains the closeout of the previous phase. No change of thresholds.
- Writer 125: prioritize tonal seed generation. Begin with bounded robust multiband refit of existing typed stereo bands, evaluating actual native static response on the exact supported T01 population. This is an additive primitive, not a port or reproduction of the seven-band offline prototype. Keep M09 standard as control; distinguish proxy cost from M08/M10 and verify full native PCM fresh. Expand to new admissible frequency/Q choices only with explicit geometry and ID authority. Do not replace active user bands without consent.
- Next focused seed A/B: same binary, WAV, cap 16, Amount, rate, ceiling and owner; compare standard seed, improved tonal seed alone and with authorized headroom-limited gain; measure T01/T06, all four Achieved, target costs, vetoes and actual attempts. Peak repair is a separately identified experiment. Never infer native admission from proxy scores.
- Dynamics: quantify expansion versus reduction at each time scale; investigate D10/D11 and exact micro-event coverage; test Compressor and Transient Shaper standalone and in isolation on a common admitted parent, with no silent activation or routing changes. Preserve ordinary TS→COMP order until paired evidence supports a change.
- Archive: nominate 3–4 distinct complete admitted centers (overall, Tonal, Dynamics, active Gain+DSP). The current compact nomination primitive is diagnostic only; retaining full authenticated native evidence or spending a fresh accounted measurement is required before using a nonwinner for refinement. Follow with Pareto diversity, deterministic restarts and adaptive budget allocation, not an uncontrolled increase of IDIR attempts.
- Success criterion for research promotion: Total above 7.5997%, all requested domains positive beyond replication tolerance, Tonal and Dynamics above canonical baseline, Stereo and Loudness assessed independently against the stronger usable controls. Pre-register noninferiority margin; preserve hard gates, full coverage, fresh M13/owner checks, exact graph, undo and manual editing. If no qualifying candidate exists, report frontier, not a changed scoring formula.
- Subsequent validation: known-DSP fixtures at six rates, then authorized multi-pair corpus, same-mix and unrelated-track groups, timing/memory and blinded level-matched listening. No new persistent DSP instances. Single writer remains the only operational publisher.

## Status

New primitives and regression sources are staged on writer 125, not built or qualified. Native policy wiring, A/B profile, full robust spectral estimator and Dynamics multi-scale estimator remain to implement. No claim of numerical improvement on the native benchmark is made.

## Prototype receipt and independent reproducibility

The PO supplied RGS_MasterLab_AutoMatch_L3_Prototipo.zip, containing rgs_l3_seed_probe.py and the two JSON reports (music and synthetic). The writer recreated both 32 s synthetic WAVs with the documented NumPy PCG64 seed and seven-band known response, using NumPy 2.3.5 / SciPy 1.17.0, then executed the supplied script with --tonal 1 --dynamics 0. Both WAV SHA-256 values matched the supplied report exactly (d26ad804659f25b76147b8a37c491484a7498462ba63f1c7179927d611669864 and b9b844cdf66fb82c9a61a281992c63f8969558c6c0f9c60c5b2e47c61474ebd2). All seven fitted gains matched exactly. Holdout distance 1.1998197778004929 -> 0.1536520846384349 dB. This reproduces the synthetic proxy, not the native engine or music run. The two music WAVs are not included in the ZIP and were not rerun by this writer.

The actual prototype uses seven fixed stereo Bell centers 63/160/400/1000/2500/6300/12000 Hz, Q=0.7, bounds +/-4 dB, soft-L1 residual scale 1.5, appended 0.7*g regularizer, median midband offset (200-4000 Hz), log-smoothed dual Welch PSD and a full PCM rerender for scoring. The writer's current bounded native refit instead uses existing authorized M09 geometry (up to six bands, +/-3 dB) and native T01 support; it is not the same algorithm. Keep these as distinct A/B hypotheses. Before a seven-band native experimental replay, verify the typed PEQ capacity, owner allocation and routing rules, rate-dependent bounds and consent; do not silently expand the frozen M09 family or hardcode the music-specific fitted gains as a production seed. The supplied music gains may serve as a fixed diagnostic witness on the exact hashed inputs only.
