# AutoHeal M05 — experimental end-to-end validation (NON-FQ)

Status: **NON-FQ experimental validation only**. No production admission, no physical
listening, no Overtone, no Product/Qt integration, no FQ and no main merge.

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
