# L3 — Outcome-driven AutoMatch: conditional Product Owner proposal
Date: 2026-12-02 — Chat Operativa 116.
Status: PROPOSED / DEFERRED / EXPLICIT PO APPROVAL REQUIRED. This is not authorization to implement, change default policy, or amend frozen numerical contracts.

## 1. Decision gate and rationale
Complete current reachability, seed geometry, adaptive Dynamics, IDIR, M11 and independent stereo research; then test other PREPARED/REFERENCE pairs, not just Music Replay. The PO's practical concern is whether simultaneous improvements above 50% in all four domains are systematically achievable. This is a review trigger, not a threshold for admission, universal theoretical bound or new score calibration. Use the existing [corpus calibration roadmap](L3_CORPUS_CALIBRATION_AND_UI_DECISION_20261201.md), known-attainable DSP-generated controls and held-out musical pairs. Keep independent domain maxima separate from scores of a single admissible graph; report paired coverage, negative results, convergence and budget. Do not select a relaxed policy on the basis of maxima. Retain Strict and unchanged production GUI/solver until explicit PO decision.

## 2. Preserve visual design
Retain the five circles, dimensions, layout, arcs, colors, glow, breathing animation, DSP synchronization, numeric positions, AutoMatch button, three modes, status/message bar. Do not redesign satisfactory visuals.

## 3. Domain inclusion, not requested percentages
If approved, transform Tonal, Dynamics, Stereo, Loudness into circular on/off buttons, all selected by default. Remove rotation, drag, wheel, numeric target entry, alternative sliders and every target-percent input. Evaluate Total as optional select-all/deselect-all plus aggregate indicator; define no-selection behavior before implementation. Nonselected domains remain protected against indiscriminate regression. Three modes must remain meaningfully differentiated after solver review.

## 4. Honest live arcs
Start each new search at zero. Update all five values atomically from the same currently selected, completely measured and accepted candidate, not per-domain maxima. Smoothly animate increasing AND decreasing arcs, proportional to measured improvement. No artificial progress or time mapping; no failed, partial, hypothetical, or rejected candidate. Example A T32/D18/S25/L42 to B T27/D30/S31/L39: T and L shrink. The candidate ID, PCM identity, baseline, score revision and selection provenance must accompany the snapshot. No monotonicity constraint per domain.

## 5. Activity is separate from outcome
Reuse breathing glow, only for domains of DSPs currently under search, synchronized with those modules; Total signals overall activity. Arc length is outcome, glow intensity is activity. Activity at zero improvement must still be visible. Stop pulsations at terminal state; keep final arcs stable. Define cancel/error/no-improvement handling without showing stale or unqualified values.

## 6. Numerical meaning
One measured percentage per domain and Total. Remove Requested Match, requested/achieved deltas, target-miss labels and target-miss color states from production GUI. Evaluate labels TONAL, DYNAMICS, STEREO, LOUDNESS, TOTAL IMPROVEMENT. Values are mathematically defined improvement from the formal baseline toward REFERENCE, not absolute similarity. Preserve raw metric meaning at 100%, signed regressions and unavailable evidence; no rescale or hidden negative values. Specify negative arc presentation without conflating deselection, zero, negative and unavailable.

## 7. Solver architecture
Research objective and candidate selection before changing GUI: total improvement, balance over selected domains, DSP interactions, IDIR, qualitative protections, independent True Peak/stereo, numerical validity, compute budget, convergence and diminishing returns. Do not let one large domain dominate by default; compare same-pool/equal-budget strategies and tradeoffs. Do NOT simply set four fixed targets to 100%; current Amount/target semantics may alter proposals, ranking and admission. No policy relaxation implied. Validate three modes against revised semantics. Maintain the existing single engine and registry.

## 8. Apply and provenance
Final circles refer to exactly one selected candidate. Apply its configuration to ordinary canonical MANUAL DSP slots per [existing unification ADR](L3_ADR_CANONICAL_MANUAL_DSP_UNIFICATION_20261130.md). Preserve fine tuning. Recalculate or explicitly invalidate improvement after edits affecting measured PCM, baseline or reference. Preserve exact identity and independent M13 checks; no shadow candidate authorizes Apply.

## 9. Compatibility
Plan versioned project migration from legacy Requested values (no silent reinterpretation as Achieved), domain selection persistence, optional result provenance, Undo/Redo, numerical reports, Copy AutoMatch Verification, telemetry, tooltips, Music Replay, focused/Product CI. Preserve unknown/degraded content according to existing contracts. Retain historical reports and reproducibility.

## 10. Acceptance criteria if later approved
No residual percentage-target input; correct domain toggles/default; arcs increase/decrease; five values one accepted candidate; glow synchronized even at zero; rejection/partial never published; no artificial progress; cancel/error/no improvement; final PCM/configuration/metrics consistency; post-edit invalidation; migration/Undo/Redo; minimum window size; no material performance regression. Validate actual Windows artifact and native solver, not just QML mockup.

## 11. Roadmap
Phase A (current): CI128 shadow/geometry qualification, D12 diagnostic and independent stereo, adaptive proposals, IDIR and current investigation, level-matched blind listening. Phase B: representative private corpus and held-out validation; compare equal-budget simultaneous all-domain outcomes, single-domain ceilings, attainable controls and listening. Phase C: present evidence and alternatives to PO. Phase D: only after explicit PO authorization, design solver objective, migration and GUI changes as separate coherent qualified lots. This document and roadmap entry are documentation only. No FQ, promotion, default or product behavior change follows from this proposal.
