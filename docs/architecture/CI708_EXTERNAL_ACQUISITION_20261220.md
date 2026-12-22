# CI708 cumulative external acquisition — NON-FQ

Parent CI707 exact remote HEAD `6d1add891fd3e46cfd9c5a83077bda1405ba7190`,
[run 50683858439](https://github.com/casaferla/RGS-MasterLab/actions/runs/50683858439)
FAILURE. The Product C4456 and Music Replay C2373 test compilation failures
are repaired by distinct local variable names; no historical gate dropped.
All other 707 edits and findings remain present, pending actual Windows CI.

External contributions from OpenCode Go/DeepSeek, common baseline CI706
`3e0b6bf588f82d98305d59470ad2297afa3b811e`. Original ZIPs retained by PO.
Imported source/test infrastructure only, not delivered build logs/CSV,
not an indiscriminate patch application. No productive kernel changes.

- M02: opt-in bench, CSV under build working directory; nonzero return for
  harness errors, mandatory identity failures or rejected-proposal violations.
  Current full run: 92 rows, no harness errors, exit 1 for the deliberate
  wrong-routing Dehum case (unaffected left channel changed). The result is
  retained as a negative experimental finding, not masked or a Product gate.
  DC detector -> actual observed mean -> native subtraction on short-tail
  stereo case improved RMS 0.01767766953 to 0.000002946216875, other channel
  bit-exact. Declick/Decrackle detector-selected one-sample repair paths
  exercise real kernel selection, but did not improve the two probe cases;
  no admission. The original oracle cases remain comparative evidence.
- M03: all seven experimental detectors and original corpus, baseline bridge
  compiled against actual source. Linux g++ strict FP build/run exit 0,
  150 calibration / 150 held-out cases, all 84 positives recognized, zero
  held-out candidate FPs, edge robustness PASS. Unique closest event match
  per truth/prediction and matching channel; short final DC block merged
  into preceding window. Local independent confounder witness exit 0:
  short-tail DC score 0.0249766; unique channel matches 1/2.
  Clean 50 Hz score 1, 49 Hz line score 0, quantized clean 25 Hz Declip score
  0.553125: unresolved; no productive use. No real-music generalization.
- Dehiss/Denoise: candidate scores/generators and repair primitives retained;
  score alone cannot prove uncontaminated noise profile or authorize repair.
  Detector-to-profile support validation is deferred rather than guessed.
  Declip Burg ridge and Hermite route experiments retained from M02; no
  loosening of productive guards. Dehum external authority/routing and
  late-stage full product integration unresolved.

Both experiments are opt-in via RGSML_BUILD_AUTOHEAL_EXTERNAL_EXPERIMENTS
(default OFF); separate from Product gates, no physical authorizations.
M03 standalone CMake also remains available. Local g++ compiled both
benches and findings; MSVC/Qt and visual acceptance NOT RUN locally.
All governance/HOLDs unchanged, Single-Writer, O2-P1 frozen, V2 default,
no main/FQ/physical listening. No subsequent macro-lot authorized until
CI result and PO local collaudo; use exact new HEAD for future OC copies.
ContentBox mirror not verified.
