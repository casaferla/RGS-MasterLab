# AH-01 — AutoHeal M05 clipping audit and regression boundary (NON-FQ)

Baseline: `d381c22b4e6fbca5860ca0c00d3844e96549c679` (main consolidated, CI713
non-FQ). Local branch `work/ah-01-m05-20261222`; no push, PR, CI, FQ, main
merge, default-V2 change, O2-P1 change or productive AutoHeal admission.

## Finding

CI713 reported 13 Standard and 19 Extended M05 cases with `clipping_introduced`
greater than zero. All 13 Standard case IDs are a subset of the 19 Extended
cases: there are 19 distinct cases, not 32.

The previous M05 (and M02) metric counted every output sample with `|y| > 1.0`
where the input sample was within `[-1,1]`. In the Declip corpus the clean
reference deliberately peaks above 1.0 (for example 1.25 or 1.35) and the input
is hard clipped to +/-1.0; legitimate declip restoration therefore necessarily
produces samples above +1.0. In combined `clip_plus_dc` / `clip_plus_noise`
cases, the DC Offset stage removes a global mean and moves an existing clipped
plateau slightly across +/-1.0 without creating any new flat-top clipping.
Sample peak above 1.0 is not true peak and is not clipping by itself.

Detailed evidence (per-case peaks, true peak, restored samples, stage causality)
is delivered in `AH-01_DELIVERY.zip`.

## Correction (experimental paths only)

- Shared `tests/experimental/autoheal_common/clip_audit.hpp` defines introduced
  clipping as new nonzero flat-top equal-sample runs (length >=2, at least 25%
  of channel output peak) not contained in an input flat run at the same
  interval. Preexisting plateaus, DC-shifted plateaus and legitimately restored
  peaks are not introduced clipping; a genuinely new flat-top run is still
  detected.
- M05 results CSV keeps `clipping_introduced` with the corrected definition,
  adds `clipping_runs_introduced` and separates legacy raw amplitude crossings
  into `over_unity_added_samples`. Sample peaks (`peak_before`/`peak_after`) are
  reported separately from production M16 4x true peak
  (`true_peak_before_linear/db`, `true_peak_after_linear/db`), without claiming
  Gate G qualification.
- M02 uses the same shared clipping audit definition.
- Seven regression checks added (56 total edge checks: 49 prior + 7 new),
  covering six rates, mono/stereo, declip restoration, DC-shift plateau,
  genuinely new flat-top detection, shortened preexisting plateau, zero/silence
  runs, true peak distinct from sample peak, and nonfinite refusal. PowerShell
  cumulative QA expectation updated to 56.
- No threshold, detector policy, repair kernel, limiter, normalization, case
  exclusion, REVIEW_ONLY reclassification or productive admission was changed.

## Verification scope

Standalone Clang ARM64 Linux build; Standard 426/426 and Extended 558/558 exit
0; 56/56 edge checks PASS; all original case decisions/status/RMS/change metrics
identical to baseline; holdout manifest hashes unchanged; 0 introduced flat-top
clipping cases in both modes with legacy over-unity counts retained (13/19
cases). M02 runner remains 92 rows with unchanged detection/repair counts
(Declip 12 FN, 13 abstentions, 5/17 repair successes); only its misleading
clipping values on successful declip restorations become 0. M03/M04 local runs
remain PASS and are censused in the delivery report. Windows MSVC/Qt execution
and physical/FQ qualification were not run and are not claimed. All HOLDs,
O2-P1 freeze, default V2 and Single-Writer constraints remain unchanged.
