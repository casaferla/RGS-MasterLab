# AH-02R — AutoHeal Math Insight completion and corrections (NON-FQ)

Baseline: `d381c22b4e6fbca5860ca0c00d3844e96549c679` (main, unchanged).
AH-02 parent preserved: `2793816fa4309688981431010ef15349838aa2bc` on
`work/ah-02-insight-20261222` (branch untouched). AH-01 preserved:
`b526dccabdd61f9a69cb45db35580850e847febc` on
`work/ah-01-m05-20261222` (branch untouched). Local only; no push, merge,
CI, FQ, main change, physical listening, DSP change, HOLD release or new
intervention authority.

## Classification axes

The 80-row matrix (`AH02_MATH_INSIGHT_MATRIX_20261222.csv`) now carries both
mathematical/reference availability and the actual authorized Product
runtime chain (`seven_module_scope`, `runtime_availability`,
`runtime_source_file_symbol`, `runtime_parameters_units`, `runtime_state`,
`runtime_asset`, `runtime_test`, `residual_impediment_category_and_prerequisite`).
Global counts: **VERIFIED 5 / IMPLEMENTABLE 60 / BLOCKED 4 /
NOT_APPLICABLE 11** for **80 unique IDs**.

| Family | Total | VERIFIED | IMPLEMENTABLE | BLOCKED | NOT_APPLICABLE |
|---|---:|---:|---:|---:|---:|
| DC Offset | 11 | 2 (`DC-01`, `DC-02`) | 6 | 2 (`DC-10`, `DC-11`) | 1 (`DC-03`) |
| Dehum | 18 | 1 (`DH-01`) | 17 | 0 | 0 |
| Declip | 16 | 1 (`CL-01`) | 13 | 2 (`CL-08`, `CL-16`) | 0 |
| Denoise/Dehiss | 15 | 0 | 15 | 0 | 0 |
| Declick/Decrackle | 10 | 1 (`IM-01`) | 9 | 0 | 0 |
| Common | 10 | 0 | 0 | 0 | 10 |

## Verified runtime associations (5 total; 2 new in AH-02R)

- `DC-01` — existing O1 mean (`dsp::observe_dc_mean` ->
  `RpRestorationObservation::from_dc` -> `RpDcAnalysisViewModel` ->
  `MathInsightTape` -> `DC-01.svg`), pending without fabricated values.
- `DC-02` — existing committed scalar subtraction
  (`RpOrdinaryProjectCommit::AppliedDcReceipt` ->
  `RpDcAppliedReviewProjection::insight_snapshot/snapshot` ->
  `RpDcAuditionEntry`/`AutoHealEventRibbon`/`AutoHealDc02Scene` and
  `AutoHealEditor` summary/MathInsightTape). Actual `stored_offset` FS,
  source interval, channel mask, owner/revision/instance and committed-only
  `repairApplied`; summary diagram asset is `DC-02` (never substituted by
  `DC-01`); veto/restore remain distinct historical/review states.
- `DH-01` — existing H1 observation (`analysis::observe_dehum_h1` ->
  `RpDehumH1Projection` -> `RpDehumH1ReadoutViewModel` -> `MathInsightTape`
  -> `DH-01.svg`), actual Hz/FS²/Hz/frame support/channel mask, pending
  without fabricated PSD.
- `CL-01` — **new**: actual runtime RAW equal-run rows from
  `RpRawShapeObservation::equal_runs` -> `RpOfflineObservationReview` ->
  `RpOfflineScanViewModel::row_insight_projection` -> `AutoHealEditor`
  observation card (`autoHealOfflineInsightAsset`) -> immutable archive
  plates `CL-01_413x168.svg`/`CL-01_511x326.svg`. Actual parameters
  `plateau_value` FS and `plateau_frames` frames, half-open interval and
  channel. State is descriptive observation only; **not** CE1/CE2
  conditional rail evidence, strict clipping, defect mask or repair.
- `IM-01` — **new**: actual runtime normalized curvature-peak rows from
  `RpRawShapeObservation::curvature_peaks` -> same scan review/view model
  chain -> `IM-01_413x168.svg`/`IM-01_511x326.svg`. Actual dimensionless
  `curvature_peak` (peak-normalized second difference/chord residual),
  native frame interval and channel. Observation only; **not** IO1/IO2
  compatibility bound, causal proof, detector, defect mask or repair.

The private CE1/CE2 and IO1/IO2 reference mathematics remain unimplemented
runtime; no experimental/reference algorithm was activated to gain visual
coverage. Raw `noise` flatness, `hiss` high-frequency fraction and `crackle`
curvature-outlier density rows carry **no** fabricated schema association:
the schema matrix has no exact observation row for those scalar descriptors.

## Corrections

- Split the invalid multi-variable `const auto` declarations in
  `RpDcAnalysisViewModel::refresh()` and
  `RpDehumH1ReadoutViewModel::refresh()` into separate declarations; added
  explicit `<QThread>`/`<QVariantMap>` includes and audited Q_PROPERTY/MOC,
  types and owner-thread access for all new mandatory adapters.
- `MathInsightTape.qml` validates schema ID, mapping/diagram ID, owner
  generation/run, instance, revision, state, parameters/units/channels,
  half-open interval and repair/observation distinction. Stale, revoked,
  missing and invalid projections withhold; legacy key-only fallback cannot
  reappear after a projection was supplied and is disabled in native mode.
  Pending shows no value. The metadata strip is a reserved layout child, not
  an overlay, so it never covers the diagram viewport; navigation/page count
  and resize remain coherent.
- `AutoHealEditor.qml` validates model state/schema/owner/identity, exposes
  `nativeRequired` when models exist, passes the selected projection schema
  identity, includes DC-02 applied receipt summary with real offsets and
  displays asset cards only for the new verified runtime observation rows.
- `AutoHealEventRibbon.qml` validates exact DC-02 identity/state/
  `repairApplied`/actual `stored_offset` FS parameters before presenting an
  applied scene; revoked/invalid/stale snapshots withdraw.
- `AutoHealOverviewHighlight.qml` unchanged in behavior: extended/whole span
  withholds interior fill to avoid indiscriminate waveform dimming while
  keeping readable clamped Start/End boundaries; Bin/Restore untouched.

## Seven-module coverage

| Module (seven-module axis) | Matrix rows scoped | VERIFIED | Runtime state |
|---|---:|---:|---|
| DC offset | 11 | 2 | O1 observation + committed DC-02 receipt; remaining private/blocked/contextual |
| Dehum | 18 | 1 | H1 observation; 17 private references no admitted runtime |
| Dehiss | 15 (all NO rows; `NO-05` Dehiss-specific, 14 shared) | 0 | no exact Product runtime schema association; private refs only |
| Declip | 16 | 1 | observed equal-run plateau only; private CE/Burg/fallback not runtime |
| Denoise | 14 (shared NO rows, excluding Dehiss-only `NO-05`) | 0 | raw flatness/high-fraction/crackle rows are not exact NO schema mappings |
| Declick | 10 (shared IM rows) | 1 (`IM-01` observed curvature peak) | private IO/IK/IH/IM evidence not runtime |
| Decrackle | 10 (shared IM rows) | 1 (`IM-01` observed curvature peak) | private IO/IK/IH/IM evidence not runtime |

Shared NOISE/HISS rows apply to both Denoise and Dehiss; shared CLICK/CRACKLE
rows apply to both Declick and Decrackle. Counts are coverage scope (row may
apply to both), not an assertion of two independent implementations.

## Residuals

- 60 IMPLEMENTABLE: private/reference mathematics and parameters exist but
  no admitted Product event/receipt/owner/ViewModel/QML/asset chain is
  wired. These are not presented as executed runtime operations; they need
  separate admitted owners/receipts, policy and qualification.
- `DC-10`, `DC-11`: governance HOLD (DR1/O2-P1 review/audition owner and
  consent/policy not admitted).
- `CL-08`: H11a production confidence policy/runtime binding HOLD.
- `CL-16`: no materialized integer frame-budget native carrier.
- `DC-03`, `CA-01..CA-10`: contextual/conceptual only, never executed events.
- Dehiss/Denoise/Declick/Decrackle have no additional exact runtime schema
  association beyond the preserved CL-01/IM-01 descriptive shape rows shown
  above; no association by analogy was created.

## Verification

Native standalone C++20 warnings-as-errors test PASS (see delivery logs),
matrix/archive verifier PASS, immutable copied v2 asset SHA checks PASS,
`git diff --check` PASS. Qt/QML/MOC/MSVC/Windows compilation, QML rendering,
screenshots and CI714 are **NOT RUN** in this environment; static Qt type/API
audit and `QT_WINDOWS_CHECKLIST.md` are delivered. State: **NON-FQ**.
