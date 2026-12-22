# AH-03 — Math Insight native diagnostic runtime (NON-FQ)

Baseline main: `d381c22b4e6fbca5860ca0c00d3844e96549c679` (unchanged).
AH-01: `b526dccabdd61f9a69cb45db35580850e847febc`. AH-02:
`2793816fa4309688981431010ef15349838aa2bc`. AH-02R:
`efdffca668a996e066b44bad0bd2968161c37bfe`.
Combined expected tree before AH-03: `4c89cc8d555e406ec265304171a8ac0cb0bf6949`
(verified by local cherry-pick of AH-01 onto AH-02R; original commits preserved).

Status: diagnostic-only native infrastructure. No push, PR, CI, main change,
FQ, physical listening, PCM publication, SOURCE/PREPARED/PROCESSED mutation,
preview/export, consent, Undo/Redo or productive AutoHeal admission. O2-P1
frozen and default V2 unchanged. DC-10/DC-11/CL-08 HOLD preserved; CL-16 still
blocked (no authoritative native frame-budget carrier); DC-03 and CA-01..CA-10
remain non-operative context.

## Common carrier and state separation

`ah_math_insight_diagnostic_common.hpp` and `ah_math_insight_presentation.hpp`
provide one typed `DiagnosticSnapshotInput` -> `InsightSnapshot` path for the
60 IMPLEMENTABLE schemas. Each binding fixes:

- exact schema ID, mapping `{ID, ""}`, classification `IMPLEMENTABLE`;
- one origin state only: `observation_ready` (measurement/evidence),
  `diagnostic_hypothesis` (alternatives/hypotheses/selection) or
  `diagnostic_simulation` (isolated private simulation/guard/fit/kernel);
- exact native source symbol, parameter names/units, half-open source-frame
  interval, per-channel labels and channel mask;
- real owner `{generation, run}`, `instance`, `revision`; `stale` withheld;
- immutable asset paths `qrc:/rgsml/autoheal/v2/<ID>_413x168.svg` and
  `_511x326.svg` (all 120 files copied byte-identically from the v2 archive).

`validate_snapshot()` accepts only the binding's exact state and parameter
names/units, finite values, exact channel mask and valid half-open interval.
For all 60 diagnostic schemas `repair_applied` is always false and `applied`
is refused (`applied_requires_committed_receipt`). The only `applied` schema
remains the authenticated DC-02 committed receipt; O1/DC-01, DH-01, CL-01 and
IM-01 retain their existing verified semantics.

## Per-family native diagnostic carriers

All functions execute the actual private/reference mathematics on immutable
input spans or private copies; none writes audio or mints a receipt.

- DC-04..DC-09 (`ah_math_insight_diagnostic_dc.hpp`): `dc_reference_measure`,
  `dc_reference_bias_interval`, `dc_ds1_grid`, `dc_ds_reference`.
- DH-02..DH-18 (`ah_math_insight_diagnostic_dehum.hpp`):
  `dehum_reference_conditional_peaks`, `dehum_reference_harmonic_intersection`,
  `dehum_reference_configuration_valid`, `dehum_reference_materialize_group`,
  `dehum_reference_crop`, `dehum_qo_reference_epsilon`/`score_lower`,
  `dehum_reference_compose_he2`, `dehum_reference_transfer_bound`,
  `dehum_reference_disjoint_sets`, `dehum_reference_materialize_independent`,
  `dehum_reference_impact`, `dehum_reference_bank_count`/`ordinals`,
  `dehum_qo_reference_search`.
- CL-02..CL-07, CL-09..CL-15 (`ah_math_insight_diagnostic_declip.hpp`):
  `DeclipH10GeometryIndex::context`, `declip_burg_side_reference` and
  `declip_burg_predict_reference`, `declip_fusion_reference`,
  `declip_hermite_stage_reference`, `declip_positive_amount_reference`,
  `declip_cc1_reference`, `declip_cb1_cb2_reference`,
  `declip_burg_centered_reference`, `declip_lpc_raw_guard_reference`,
  `declip_hermite_prediction_reference`,
  `declip_hermite_raw_guard_reference`, `declip_ce1_reference`,
  `declip_cb1_cb2_context_reference`.
- NO-01..NO-15 (`ah_math_insight_diagnostic_noise.hpp`):
  `NoiseReferenceGrid::create`, `noise_reference_profile`,
  `noise_nb1_plan`/`noise_nb1_reference`, `noise_reference_gain`,
  `dehiss_reference_weight`, `noise_reference_crop`,
  `noise_nb2_energy_reference`, `noise_nt1_reference`, `noise_nt2_plan`,
  `noise_ns1_reference`, `noise_ns2_reference`, `noise_nr1_reference`.
- IM-02..IM-10 (`ah_math_insight_diagnostic_impulse.hpp`):
  `impulse_ih1_reference`, `impulse_ih2_reference`, `impulse_im1_reference`,
  `impulse_im2_records`, `impulse_reference_least_squares`,
  `impulse_reference_components`, `impulse_reference_crop`,
  `impulse_is1_box`/`impulse_is1_reference`.

## Off-UI execution, QML and ViewModel

- `ah_math_insight_diagnostic_runner.hpp` provides an off-UI `std::thread`
  job boundary with cooperative cancellation token and generation/run publish
  identity; heavy execution is never performed inside QML or ViewModel getters.
- `RpMathInsightDiagnosticViewModel` exposes the typed 60-schema catalog,
  selected-schema projection, owner binding, worker token, publish validation,
  cancellation, revocation and project/source invalidation. Foreign owner,
  stale revision, stale token and post-revocation publication are discarded.
- `ah_math_insight_qml.hpp` adds `diagnosticOnly`, `originKind`, `assetCompact`
  and `assetExtended`; existing keys preserved.
- `MathInsightTape.qml` carries exact `schemaRules` for all 60 schemas (state,
  parameter names/units), validates identity/stale/revoked/parameter/interval/
  asset, resolves qrc v2 assets, and labels diagnostic states. `AutoHealEditor`
  accepts an optional read-only `diagnosticModel`; ordinary Product leaves it
  null, so no new Product action or automatic algorithm activation occurs.
- All 120 SVG files are exact archive members with verified SHA-256; no header
  or artwork edit.

## Tests

`tests/unit/app/test_ah_math_insight_diagnostic.cpp` (pure native C++20,
warnings-as-errors, registered as `rgsml_ah03_math_insight_diagnostic_tests`)
exercises all 60 schemas with real fixture inputs and positive builders plus,
for every schema: missing parameter, wrong unit, NaN, bad channel, invalid
interval, zero owner, foreign owner update, stale withholding, revoked
selection, forged repair and forged applied state.

`tests/unit/app/test_ah_math_insight_registry.cpp` (AH-02R 1369-check
regression) remains intact. `tools/qualification/verify_ah03_math_insight.py`
verifies binding/matrix/QML/assets consistency. Qt/MOC/MSVC/QML rendering and
Windows execution are **NOT_RUN** in this environment (toolchain unavailable)
and are never replaced by static audit PASS.
