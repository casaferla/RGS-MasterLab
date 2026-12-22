# AH-02 — AutoHeal Math Insight: 80 schemas (NON-FQ)

Baseline: `d381c22b4e6fbca5860ca0c00d3844e96549c679` (CI713 tree, main
consolidation). Local branch `work/ah-02-insight-20261222`, independent of
`work/ah-01-m05-20261222` / commit `b526dccabdd61f9a69cb45db35580850e847febc`
which is preserved untouched. No remote write, push, CI, FQ, merge, main
change, O2-P1 change, productive AutoHeal admission or physical listening.

## Source archive verification

- File: `AutoHeal_Visual_Library_v2.0_COMPLETE_RETTIFICA_1(1).zip`
- SHA-256: `5c447a8f1cef23e3e22804cf263aa17d037aea85627990c5cc1667a41a41e4a6`
- 412 members, 80 original catalog IDs, 160 static SVG plates, 160 focus
  overlays (Glow B), 80 originals, 320 static/overlay summary hashes,
  400 XML SVG parses, 0 summary mismatches. `tools/qualification/
  import_ah_visual_v2.py` and `verify_ah02_math_insight.py` validate the
  archive and the matrix against the catalog/manifest. No SVG byte changed.

## 80-schema inventory and classification matrix

Machine-readable matrix (80 rows):
`docs/architecture/AH02_MATH_INSIGHT_MATRIX_20261222.csv`.

The matrix has one row per original ID with: family/module/phase/authority,
meaning, limit, detector, native operation symbol, observation/repair state,
real parameter source file/symbol, parameter units, selection conditions,
both approved asset paths and hashes, source math status, classification,
rationale and test.

Classification semantics:

- **VERIFIED (3)** — native evidence-to-schema association implemented and
  exercised read-only in this lot with actual parameters/units/channel/range:
  - `DC-01`: O1 descriptive per-channel mean (`dsp::observe_dc_mean` →
    `RpRawDcSnapshotJob` → `RpRestorationObservation::from_dc`), observation
    only; pending explicitly carries no measured value.
  - `DC-02`: existing committed scalar subtraction receipt association
    (`RpOrdinaryProjectCommit::AppliedDcReceipt` →
    `RpDcAppliedReviewProjection`), preserved with exact `{DC-02,stored-dc}`
    mapping and applied-only semantics; actual per-channel offset and source
    region/channel mask are now projected read-only.
  - `DH-01`: H1 Hann-weighted diagnostic observation
    (`analysis::observe_dehum_h1` → `RpDehumH1Projection`), actual requested/
    measured frequency, one-sided PSD, frame support and channel mask;
    observation only, never a filter or causal inference.
- **IMPLEMENTABLE (62)** — concrete private/reference native source symbols
  and real parameter/unit domains exist in the repository for a later
  read-only association, but no admitted Product runtime event/owner exists
  in this lot. They are explicitly refused as live runtime mappings by the
  presentation validator. Private/reference code is not represented as an
  executed Product operation.
- **BLOCKED (4)** — `DC-10`, `DC-11` (no admitted Product review/audition
  owner/policy/consent; O2-P1 frozen), `CL-08` (H11a eligibility/policy
  HOLD), `CL-16` (no current native frame-budget materialization seam).
  No mapping was invented.
- **NOT_APPLICABLE (11)** — `DC-03` contextual causal ambiguity and
  `CA-01`..`CA-10` common conceptual contracts/comparators/decisions; these
  are explanatory diagrams, not per-instance runtime events.

Per-family counts: DC 11 (1 verified, 7 implementable, 2 blocked, 1 context),
DH 18 (1 verified, 17 implementable), CL 16 (14 implementable, 2 blocked),
NO 15 (15 implementable), IM 10 (10 implementable), CA 10 (all conceptual).
Total: 80.

## Native presentation association implemented

New pure headers in `app/src/internal/`:

- `ah_math_insight_registry.hpp`: the immutable 80-row schema table and
  classification.
- `ah_math_insight_presentation.hpp`: validated `InsightSnapshot`,
  `InsightParameter` (name/channel/value/unit/finite), half-open
  `InsightInterval` (first/end/channel mask), verified binding table,
  builders for DC-01, DC-02, DH-01, stage-to-presentation mapping and
  owner/run-bound `InsightSelection` (selection change, stale, revoke,
  review veto/restore distinct from applied). Non-verified schemas,
  missing/nonfinite parameters, invalid intervals, forged applied claims
  and channel-mask mismatches are rejected. Pending observations carry no
  fabricated measurement.
- `ah_math_insight_qml.hpp`: read-only conversion to `QVariantMap` for QML.

View models now expose `insightSnapshot` from actual native owner-revalidated
records:
- `RpDcAnalysisViewModel`: O1 pending/ready snapshot with actual `means_fs`,
  channel L/R/C, half-open analysis interval, owner/request identity.
- `RpDehumH1ReadoutViewModel`: H1 pending/ready snapshot with actual requested
  Hz, measured bin Hz, one-sided PSD FS²/Hz, support interval/channel mask.
- `RpDcAppliedReviewProjection::snapshot`: preserved exact DC-02 keys and
  added read-only actual stored offsets (FS), source window/channel mask,
  explicit `applied` state and source symbol; existing tests still receive
  the same required keys.

No DSP, threshold, detector policy, preset, default, consent, O2-P1 or
production activation changed.

## CI713 Math Insight findings corrected (presentation only)

- `MathInsightTape.qml`: projection-driven compact metadata strip
  (`autoHealMathInsightMeta`, `autoHealMathInsightStateBadge`,
  `autoHealMathInsightParameters`) with explicit state and actual values;
  `Pending · no data` never shows a fake zero; invalid/nonfinite values show
  `Unavailable · invalid native parameter`; no large text-only DC card and
  no repair claim for observations. Diagrams use preserved v1.5 assets and
  preserve legacy behavior without a projection. Both pages are clipped to
  the viewport width/height and `verifyLayout()` checks containment,
  resize and metadata overflow. `AutoHealEditor.qml` routes the validated
  active native snapshot into the tape.
- `AutoHealOverviewHighlight.qml`: preserves local region fill/color and
  adds explicit `autoHealOverviewBoundaryStart`/`End` lines. For extended
  or whole-source DC observations (`extendedSpan`, ≥85% width or whole
  scope) the interior fill is withheld so the waveform is not indiscriminately
  washed/dimmed; boundaries remain legible and clamped inside the overview.
  `Bin`/`Restore` controls and assets/interactions were not modified.

## Tests and local verification

Actual local command (standalone C++20, warnings-as-errors, no Qt):

```
g++ -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror -Iapp/src \
  tests/unit/app/test_ah_math_insight_registry.cpp -o /tmp/opencode/ah02_test
/tmp/opencode/ah02_test
python3 tools/qualification/verify_ah02_math_insight.py
python3 tools/qualification/import_ah_visual_v2.py \
  'AutoHeal_Visual_Library_v2.0_COMPLETE_RETTIFICA_1(1).zip'
```

Result: `AH02_MATH_INSIGHT_TESTS=PASS checks=1323 schemas=80 verified=3
implementable=62 blocked=4 not_applicable=11`;
`AH02_VERIFY=PASS`. The native test covers inventory 80 unique IDs and
classification, DC-01 actual/ pending/missing/nonfinite/channel/interval/unit
and forged repair, DH-01 actual/missing/nonfinite/overflow/short-long support,
DC-02 committed receipt/offset/changed mask/stale/review states/veto/restore,
blocked/unverified mapping refusal, stage mapping, selection change, stale,
revoke, and no-fake summary. Added Qt test slots
`autoHealInsightTapeNativeProjectionLayout` and
`autoHealOverviewHighlightExtendedSpanAvoidsDimming` in
`tests/ui_smoke/test_numeric_focus.cpp` are compiled/executed only in CI714
because Qt/Windows is unavailable locally; they are not claimed as executed.

## Remaining limits / dependencies / CI714 checklist

- Qt/QML/Windows rendering, real image loading and pixel/layout checks are
  NOT yet executed. CI714 must run `rgsml_numeric_focus_tests`,
  `rgsml_ah02_math_insight_tests`, existing AutoHeal M02/M03/M04/M05 gates
  and the real Windows Product QML smoke (`main.cpp` H1 idle/measured and
  DC-02 native receipt paths).
- Verify at minimum 1184x688 dock/undock, 413x194 / 511x352 and DPI scaling:
  no text overflow, no clipped second card, state badge/parameter strip
  contained, pending shows no fake value, invalid params explicit.
- Verify overview boundaries and no waveform wash for long/whole DC
  observations in real Main; selection change/stale owner clears markers;
  Bin/Restore still work.
- Remaining 62 IMPLEMENTABLE mappings need authoritative Product
  owners/evidence (private references are not admitted Product events).
  Blocked rows `DC-10`, `DC-11`, `CL-08`, `CL-16` remain blocked; DC-03/CA
  remain conceptual. All existing HOLDs, O2-P1 freeze, default V2, no FQ /
  main merge / physical listening remain in force.
- AH-01 commit `b526dccab` is preserved untouched; AH-02 does not include
  its M05/M02 changes. No claim of AH-01 qualification or integration.
