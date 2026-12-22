# AutoHeal M04 — Cumulative Local Dry (all seven modules)

Deterministic native Local Dry extension for Windows x64 (NON-FQ).

## Scope

- Core fixture runner: `autoheal/bin/rgsml_autoheal_local_dry.exe`.
- Seven modules: Dehum, Dehiss, Declick, Decrackle, DC Offset, Declip, Denoise.
- Each module exercises the actual implemented repository primitive available at the baseline:
  - DC Offset: public `dsp::observe_dc_mean` + frozen `materialize_stored_dc_window` (plus verified explicit-zero BYPASS).
  - Dehum: private `dehum_reference_crop` + `observe_dehum_h1`.
  - Denoise / Dehiss: private `noise_reference_profile` + `noise_reference_crop`.
  - Declick / Decrackle: private `impulse_reference_crop` with bit-exact outside-region invariant.
  - Declip: private `declip_private_burg_or_hermite_candidate` with local-only guard.
- Private reference paths are NOT Product admission. Results record `productive_path=PRIVATE_REFERENCE_NOT_PRODUCT_ADMITTED`; no productive activation is claimed.
- If the legacy Qt ProjectSession Declip dry row is available in a complete artifact (`benchmark/run_ah_local_candidate_evidence.ps1` + `benchmark/rgsml_project_session_tests.exe` + `bin/Qt6Core.dll` + `L3_ARTIFACT_PROVENANCE.txt`), it is also executed and its evidence retained. If those assets are absent (minimal staging), it is explicitly recorded `SKIP` with reason; it is never reported as PASS.

## Run

From an extracted artifact root (paths with spaces supported):

```
powershell -NoProfile -ExecutionPolicy Bypass -File .\Run-AutoHeal-Local-Dry.ps1 -Mode Standard
powershell -NoProfile -ExecutionPolicy Bypass -File .\Run-AutoHeal-Local-Dry.ps1 -Mode Extended -OutputDirectory "C:\QA\local dry session"
```

The script writes `local_dry_results.csv`, `local_dry_summary.json`, `local_dry_report.txt`, logs and (if legacy Qt assets exist) `legacy-qt/` evidence into the explicit output directory (default: new directory under `%TEMP%`). It returns the core runner exit code: `0` all mandatory PASS/BYPASS, `1` algorithmic/invariant failure, `2` infrastructure or mandatory coverage unavailable.


## Cumulative M04 + M05 (CI 710 candidate)

From the extracted Windows NON-FQ artifact, double-click
`Start-AutoHeal-Cumulative-QA.cmd`, or open a fresh PowerShell:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\Run-AutoHeal-Cumulative-QA.ps1 -Mode Standard
powershell -NoProfile -ExecutionPolicy Bypass -File .\Run-AutoHeal-Cumulative-QA.ps1 -Mode Extended
```

M02, M03, seven-family M04 Local Dry and M05 are required, not optional.
M05 requires a complete detector/repair evidence matrix, valid holdout inventory,
60 passing edge checks (49 prior + 11 AH-01/AH-03 clipping/true-peak regressions) and exact
expected case counts (426/558). A missing or invalid runner/report does not pass. All
outputs live outside the artifact in the selected report directory; inspect ZIP for
private paths before sharing.
Experimental candidate availability, abstention, measured improvement and
safety invariants remain separate; no Product admission, physical playback,
formal qualification or Overtone change is implied by these tests.
