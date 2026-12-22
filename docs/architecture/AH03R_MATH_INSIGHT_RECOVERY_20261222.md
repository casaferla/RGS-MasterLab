# AH-03R — Final AutoHeal consolidation and Math Insight recovery (NON-FQ)

Baseline AH-03: `f86cfdeab135b26c4fc3de78d301a48f7d934ddb`, tree
`646f65c9b6c3ad85b5e0c57bef5df8ef673a6cfb`; `main` CI713
`d381c22b4e6fbca5860ca0c00d3844e96549c679` unchanged. Local branch
`work/ah-03r-final-20261222`. No push, PR, merge, CI, FQ, deployment or
physical listening. O2-P1 frozen, default V2 unchanged, no productive
AutoHeal/repair admission and no productive DSP modification.

## F1 — Real Product integration

- `app/src/internal/ah_math_insight_diagnostic_product.hpp`: immutable
  `ProductDiagnosticCapture` (`audio::AudioBufferView` + owner shared lifetime,
  exact source/owner identity) and off-UI `build_product_diagnostic`.
- `RpMathInsightDiagnosticViewModel` now exposes a 75-entry catalog (60
  diagnostic + 4 isolated recovery + 11 contextual), `set_product_source`,
  `runSelected()` (capture on owner thread, private PCM copy and analysis on
  `DiagnosticJobRunner` worker), `refreshOwner()` and owner-side `completeProduct`
  rejecting stale/owner-changed/cancelled late results. Destructor cancels and
  joins. Existing `selectSchema`, `bindOwner`, `beginWorker`, `publishSnapshot`,
  `cancel`, `revoke`, `invalidateProject` are preserved.
- `main.cpp` instantiates the ViewModel, wires the real current
  `AuditionSourceSelector::raw_source_snapshot()` + authenticated
  `capture_raw_dc_product_request` owner/revision/epoch as the capture provider and
  current checker, connects source changes, and exposes
  `rpMathInsightDiagnosticViewModel` to QML. No provider/no snapshot means explicit
  refusal, never a fake model.
- `Main.qml` passes `diagnosticModel: root.appRpMathInsightDiagnostic` to
  `AutoHealEditor.qml`; the editor shows a catalog selector + explicit Run/Cancel
  control and routes only validated read-only projections to `MathInsightTape.qml`.
  `MathInsightTape.qml` has exact `schemaRules` for all 75 carrier IDs, including
  `contextual` (badge `CONTEXT · NOT AN EVENT`, zero parameters) and recovery
  states. DC-02 applied receipt and CL-01/IM-01/DC-01/DH-01 preserved.
- Product capture executes raw-derived real carriers (DC-04 exact mean, DC-09
  no-edit pair, CL-16 materialized source frame budget) and all 11 contextual
  carriers; reference carriers needing explicit experimental premises report a
  precise withheld status rather than inventing inputs.
- Tests prepared: native `rgsml_ah03r_math_insight_product_path_tests` (80 checks,
  PASS) and Qt/Windows `rgsml_ah03r_math_insight_product_tests` (real
  `RpMathInsightDiagnosticViewModel` + `audio::AudioBuffer`, NOT_RUN locally;
  Qt/MSVC absent). No Qt/QML PASS is claimed.

## F2 — Mathematical authenticity audit of all 60 carriers

Every carrier was audited against its private reference formula, parameter source,
units, channel and half-open interval. Corrections include:

- **DC-09**: `DcStudyImpactRow::square_sum` is a SUM of squared differences in
  units `2^-2148` with `row.count` as MS denominator; previous code exposed the
  sum as `edit_mean_square`. New `exact_ratio_units_to_double` performs exact
  limb division with nearest-even projection. Independent tests cover different
  lengths/same amplitude, zero, internal scope boundary/outside-scope refusal,
  non-finite input and finite overflow.
- **DH-13**: same square-sum/mean-square defect corrected by exact division using
  the actual AP1 window length; explicit scales/limits/caps; private local support
  copy. Independent mean-square test added.
- **DC-08**: interval denominator now divided exactly; explicit zero-bias premise
  and explicit impact limits; no forced premise.
- **DC-05/DC-06**: DM2 premises are explicit input fields (missing/false refused);
  residual bounds explicit; no unconditional `{true,true,true,true}`.
- **DH-02/04/05/06/07/08/09/10/11/12/13/14/15/16/17/18**: removed implicit
  radii/wave/context/options/cfg/budget defaults and hardcoded QO/transfer/search
  constants; DH-06 explicit routing + non-target preservation; DH-07 explicit T1
  geometry; DH-08/10/15 explicit premises/inputs; DH-12 centre read from actual
  materialized plan; DH-15 fabricated lambda replaced by explicit candidate score
  vector; DH-18 explicit crop bounds and exact-match refusal.
- **CL-02..CL-15**: removed auto-generated context waves and hardcoded CC1
  anchors/limits/latent intervals; explicit contexts, intervals, scope, limits,
  caps and real channel selection (CL-06 fixed channel-0 bug); CL-12 missing
  endpoint explicit; CL-14 explicit evidence rows/rail; CL-09/15 explicit
  CB1/CB2 inputs; CL-05/07/09/10/11/12/13/14/15 precondition negatives added.
- **NO-01..NO-15**: explicit window cap, tap cap, bank supports/lengths/caps,
  profile, energy/gain/band fields, explicit NB2/NT1 premises, explicit NT2 caps,
  explicit NS1 centers/radii/justification/k, explicit NS2 receipt gates and
  selection premises (no forced true); explicit NR1 scales/limits/caps; exact
  conversions.
- **IM-02..IM-10**: removed hardcoded hypothesis caps, curvature/protection/
  tap/alternative premises, LS matrices/RHS, records/domains/selected/component
  geometry, anchor curvature/justification/caps; actual component/changed/selected
  counts; no true flags substituting a check.
- All 60 have independent expected-value checks in
  `tests/unit/app/test_ah_math_insight_diagnostic.cpp` (1955 total checks,
  PASS), per-ID evidence in `AH03R_80_CARRIER_EVIDENCE_20261222.csv`.

## F3 — Clipping audit counterexample/correction

`tests/experimental/autoheal_common/clip_audit.hpp` no longer treats greater
closeness to a background/clean signal as proof of reconstruction. New classes:
`preexisting`, `dc_shifted`, `reconstruction` (reference-confirmed constant
match within documented 1024-epsilon numeric tolerance), `reference_clipping`
(variable reference one-sided beyond a constant plateau, counted in introduced),
`suspicious` (no-reference background-proximate/partial overlap, counted in
introduced), `ambiguous` (unresolved/reference mismatch, counted in introduced),
plus legacy `over_unity_added_samples` kept separate. M05 evaluation now passes
the immutable clean reference; M02 CSV also exposes the new columns.
Independent fixture `tests/unit/app/test_ah03r_clip_audit.cpp` (25 checks, PASS)
covers both polarities, below/above unity, partial overlap, DC shift, natural
plateau, reference-confirmed and non-flat legitimate reconstruction, ambiguity,
numeric tolerance, stereo heterogeneity, nonfinite and declip restoration.

Real M05 rerun (same g++ toolchain, seed 709): Standard 426/426 exit 0, Extended
558/558 exit 0, 64/64 edges PASS; holdout manifest SHAs unchanged; 0 differences
in status/decision/changed/method/params/peaks/rms/score; all BYPASS/REVIEW_ONLY
bit-exact. Actual non-zero ambiguous plateaus: 2 holdout Decrackle cases
(`crackle_on_music` 48 kHz and 192 kHz) 10 runs / 20 samples, previously hidden
as background reconstruction, now reported as ambiguous/introduced; decisions and
efficacy unchanged, no DSP/limiter/normalization change. All true-peak overshoots
preserved, max after +2.54163868 dBTP. M02 92 rows unchanged (Declip 12 FN,
13 abstentions, 5/17 repairs); M03/M04 PASS.

## Recovery of 15 excluded schemas — 80/80 coverage

Original classification counts are preserved (5 VERIFIED / 60 IMPLEMENTABLE /
4 BLOCKED / 11 NOT_APPLICABLE); separate AH-03R implementation axes distinguish
diagnostic, contextual, native test, Product wiring, Qt and productive admission.

- **DC-10 (isolated diagnostic)**: DR1 non-issuing route/stage predicate on
  explicit actual pair premises/limits; no O2-P1, review owner, consent or receipt.
- **DC-11 (isolated diagnostic)**: DR1 private aligned common-gain pair study on
  explicit actual pair/premises/gain; no transport, listening or consent.
- **CL-08 (isolated diagnostic)**: real CE2 native evidence + CC2 prerequisite
  predicate with explicit gates; production H11a policy remains HOLD; invalid
  gates refused.
- **CL-16 (isolated diagnostic)**: new checked `declip_frame_budget_reference`
  with materialized integer frame precedence and exact
  `floor(a*Fs/(1000*b))` (no round-up, no minimum-one rule, overflow/zero
  denominator refused). No productive carrier admitted.
- **DC-03 / CA-01..CA-10 (contextual)**: explicit `contextual` state carriers
  with real selected owner/interval, zero invented parameters and dedicated
  assets; explicitly not events/detectors/repairs. CA-10 preserves non-additive
  cross-term meaning; no invented score/event.
- 30 additional v2 SVG assets copied byte-identically from the verified archive
  and registered in qrc (total 154 v2 files). `MathInsightTape.qml` and matrix
  updated. Assets SHA/byte verification via `verify_ah03r_math_insight.py`.

## Verification status

- Native: AH-02R regression 1369 PASS; AH-03R diagnostic 1955 PASS;
  AH-03R product path 80 PASS; AH-03R clip audit 25 PASS; verifiers
  `verify_ah02`, `verify_ah03`, `verify_ah03r` PASS.
- Experimental: M05 std 426/426, ext 558/558, 64 edges; M02 92 rows; M03 PASS;
  M04 standard/extended PASS. Baseline/post evidence per case generated.
- Qt/MSVC/QML/rendering: **NOT_RUN** (toolchain unavailable); checklist CI714
  prepared; no Qt PASS claimed. CI/FQ/push/merge not executed.
