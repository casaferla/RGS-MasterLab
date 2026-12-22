# AutoHeal M03 experimental detector suite

Status: **NON-FQ experimental validation**. This directory contains only
standalone experimental code, synthetic generators, baseline adapters and
candidate detectors. No productive source, CMake graph, QML, Overtone,
Spectral Reconstruction or AutoHeal M02 file was modified.

## Scope

- Baseline `3e0b6bf588f82d98305d59470ad2297afa3b811e`.
- Seven detector families: Dehum, Dehiss, Declick, Decrackle, Denoise,
  DC Offset, Declip.
- Decisions exposed by the experimental policy: `BYPASS`, `REVIEW_ONLY`,
  `REPAIR_CANDIDATE`.
- No repair algorithm is implemented here.

## Important distinction: real primitives vs surrogate policy

The baseline repository does not contain a thresholded seven-family
AutoHeal detector classifier. It contains descriptive measurements and
private reference/study primitives. `src/baseline.cpp` calls the real
repository primitives:

- `rgsml::analysis::observe_dehum_h1` (analysis/src/dehum_h1.cpp, fft.cpp, hann.cpp)
- `rgsml::dsp::observe_dc_mean` (dsp/src/dc_observation.cpp, audio/core sources)
- `rgsml::app::internal::observe_raw_shape_channel` and
  `observe_raw_spectral_window` (app/src/internal/rp_raw_shape_observation.hpp)

The baseline **threshold policy** applied to those primitives is an
experimental surrogate calibrated on the calibration split only, so the
comparison with candidate algorithms is transparent. Candidate detectors
are independent experimental implementations in `src/candidates.hpp`.

The candidate code and main suite are C++17. The small baseline bridge
library is compiled as C++20 only because the unmodified repository headers
it calls require `std::span` / `std::numbers`. No Qt, FFmpeg or ONNX Runtime
dependency is introduced.

## Standalone build and run

```bash
mkdir -p /tmp/opencode/autoheal_m03_build
cd /tmp/opencode/autoheal_m03_build
cmake /path/to/RGS-MasterLab-706/tests/experimental/autoheal_m03 -DCMAKE_BUILD_TYPE=Release
cmake --build . -j4
./autoheal_m03_experiment --csv AUTOHEAL_M03_RESULTS.csv
```

The productive `CMakeLists.txt` is neither included nor edited.

## Files

- `CMakeLists.txt` — standalone experimental build only.
- `src/common.hpp` — common types, deterministic PRNG, portable FFT.
- `src/generators.hpp` — deterministic synthetic signal/scenario generator.
- `src/baseline.hpp`, `src/baseline.cpp` — real primitive adapter and
  surrogate baseline policy score producer.
- `src/candidates.hpp` — seven experimental candidate detectors.
- `src/metrics.hpp` — calibration, confusion metrics, localization.
- `src/main.cpp` — calibration split, held-out test split, CSV and edge tests.

## Result interpretation

`AUTOHEAL_M03_RESULTS.csv` contains threshold, per-case, summary and edge
rows. Calibration and held-out test use independent seeds and separate
synthetic cases. Perfect scores on this synthetic held-out corpus are not a
claim of real-music qualification, physical readiness, productive
integration or FQ.


## CI708 acquisition boundary

The opt-in integrated build is `-DRGSML_BUILD_AUTOHEAL_EXTERNAL_EXPERIMENTS=ON`.
M02 now also has an experimental native detector-to-kernel path for DC and
single-sample impulse repairs. No experimental detector is connected to the
Product owner. No threshold in these experiments is an admission threshold.
Dehum and Declip remain unadmitted (50 Hz clean note, 49 Hz hum, quantized
25 Hz clean sine confounders). Noise/Hiss scores cannot by themselves prove
noise-only training support. M02 oracle support is retained as diagnostic,
not automatically converted to production selection.
