# AutoHeal M05 — experimental end-to-end validation (NON-FQ)

Status: **NON-FQ experimental validation only**. No production admission, no physical
listening, no Overtone, no Product/Qt integration, no FQ and no main merge.

## Clipping and peak reporting (AH-01 / AH-03R)

`clipping_introduced` counts **new** nonzero finite flat-top equal-sample runs
(length >= 2) that are not preexisting/DC-shifted and are not confirmed legitimate
by a reference. There is no relative-amplitude threshold, so low-amplitude plateaus
and plateaus in a channel with a much lower peak than its companion are not hidden.
AH-03R removes the old 'closer to background/clean implies reconstruction' shortcut:
without a reference such a plateau is `clipping_suspicious_runs` (and introduced),
not reconstruction. With the immutable `clean` reference passed by M05 evaluation,
a constant reference matching the output is `clipping_reconstruction_runs`, a
one-sided variable reference beyond the plateau is `clipping_reference_clipping_runs`
(reported as introduced), and anything else is `clipping_ambiguous_runs` (also
reported as introduced). Preexisting and vertically DC-shifted preexisting plateaus
remain separate (`clipping_preexisting_runs`, `clipping_dc_shifted_runs`). Amplitude
above 1.0 is not clipping by itself; raw amplitude crossings remain in
`over_unity_added_samples` as a diagnostic and are never labelled clipping. Actual
non-zero reference-clipping counts are reported as found, not forced to zero.

Sample peak (`peak_before`, `peak_after`) and production M16 4x true peak
(`true_peak_before_*`, `true_peak_after_*`, unqualified Gate G) are reported separately;
they are not equated. The edge matrix includes 15 clipping/true-peak regression checks
(64 total, 49 prior + 11 AH-01 + 4 AH-03R) covering six rates, mono/stereo, restoration,
DC shift, new flat-top detection, low-amplitude and heterogeneous-channel plateaus,
preexisting/reconstruction/reference-clipping/ambiguous classification, plateau
shortening, zero runs and nonfinite true-peak refusal.

## Purpose

M05 validates the seven AutoHeal families (Dehum, DC Offset, Declip, Declick,
Decrackle, Denoise, Dehiss) end to end through the real unmodified 709
analysis/DSP primitives in this order:

`input-only detector policy -> decision (BYPASS/REVIEW_ONLY/REPAIR_CANDIDATE) ->
parameters/regions -> real production repairer -> output`.

The 709 baseline contains descriptive observations and private reference/guarded
repair kernels, but no admitted threshold classifier or automatic defaults. The
detector/decision layer in `src/policies.cpp` is therefore an explicitly
experimental M05 policy, calibrated only from the calibration split; the repair
execution is the real production code. Oracle clean references are never used
inside detector/parameter decisions; they are used only after rendering to score
results.

## Standalone build and run

```bash
cmake -S tests/experimental/autoheal_m05 -B /tmp/opencode/autoheal_m05_build -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/opencode/autoheal_m05_build --target rgsml_autoheal_m05_e2e -j4
/tmp/opencode/autoheal_m05_build/rgsml_autoheal_m05_e2e \
  --mode standard --output-dir /tmp/opencode/m05_out --seed 709
```

The suite itself is C++17; the small `autoheal_m05_bridge` library is compiled as
C++20 only because the unmodified production headers require `std::span` /
`std::numbers`. No Qt, FFmpeg, ONNX Runtime or network dependency is introduced.
No productive CMake graph, workflow, packaging, PowerShell, Local Dry, M02/M03
runner or GUI file is modified.

## Integration contract (M04 owner)

M04 may conditionally register the existing target without creating a fake runner:

```cmake
# only when M05 directory is present and explicitly opted in
add_subdirectory(tests/experimental/autoheal_m05)
# target: rgsml_autoheal_m05_e2e (Windows .exe, Linux ARM64/x64)
```

If the M05 directory is absent, M04 must report **UNAVAILABLE**, never a fake pass.

## CLI and outputs

- `--mode standard|extended`
- `--output-dir DIRECTORY` (results are written outside sources)
- `--seed INTEGER` (deterministic split/family seed derivation)
- Outputs in the chosen directory: `summary.json`, `results.csv`, `report.txt`
  (and `holdout_manifest.txt` for frozen holdout provenance).

Exit codes:

- `0`: mandatory seven-family/six-rate/mono-stereo coverage satisfied and no
  algorithmic/invariant violation (PASS rows may include documented abstentions;
  BYPASS rows are verified bit-exact).
- `1`: algorithmic/invariant failure (for example controlled injected failure).
- `2`: infrastructure error or mandatory coverage unavailable.

Statuses are distinguished explicitly: `PASS`, `FAIL`, `BYPASS` (actually
verified bit-exact), `SKIP`, `UNAVAILABLE`. No fabricated success is emitted.

## Corpus and holdout discipline

Deterministic C++17 generators build development, calibration and holdout splits
with independent family/scenario/split seeds. Every split covers 44.1, 48, 88.2,
96, 176.4 and 192 kHz and mono/stereo for every family, plus clean/musical,
tonal/chord/harmonic, percussion, dynamics, low level, silence, quantized,
step, localized/concomitant defects, short final blocks and numerical edges.
Thresholds are computed exclusively from the calibration split. The holdout
manifest is generated and SHA-256-frozen before holdout analysis/evaluation.

## Limits

ARM64 Linux execution does not certify Windows MSVC/Qt; the synthetic corpus does
not qualify real music; all thresholds are experimental; physical listening and
FQ remain out of scope and unchanged. See the delivery report for resolved and
residual findings.
