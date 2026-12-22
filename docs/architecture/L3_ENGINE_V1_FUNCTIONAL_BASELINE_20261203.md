# Engine V1 — functional baseline evidence, 2026-12-03

Status: **functional Engine V1 source frozen** at f209c081f2c5666d61feffa53f8758fcb34f81da. CI180 Product and CI181 normal-start activation PASS. Performance envelope remains open. No claim of formal qualification, physical performance parity or high matching quality.

## Exact evidence

- CI179 Product PASS: commit `0fa80a4ce5b9b661266a811f5968fa1ad650382b`, run [47182121382](https://github.com/casaferla/RGS-MasterLab/actions/runs/47182121382), diagnostic artifact [15765897861](https://github.com/casaferla/RGS-MasterLab/actions/runs/47182121382/artifacts/15765897861). Both controlled 48 kHz Sequential reports actually inspected:
  - Existing-instance: numerical PASS, stable IDs, no additions, PCM SHA256 `443cae06239fc9d5c50672d740f298342da56c605043344a1377f6aafd1fac95`; subsequent Fixed retained and archive reopened with exact IDs/bindings/PCM; 3 passed/0 failed.
  - Shared ordinary mixed: numerical PASS, both sources, PCM SHA256 `791ad0840b203de2ca56c8038bcd36c24d18a696bfd58e8862afec1088b06485`; subsequent Fixed retained and archive reopened with exact IDs/bindings/PCM; 3 passed/0 failed.
- CI180 Music Replay PASS: commit `dd1169d2f08e882f59df98308960bd903e0a3de1`, run [47187694165](https://github.com/casaferla/RGS-MasterLab/actions/runs/47187694165), artifact [15767741576](https://github.com/casaferla/RGS-MasterLab/actions/runs/47187694165/artifacts/15767741576). Manifest schema rgsml.mixed-ordinary-endpoints/2, profile mixed-ordinary-endpoints, attempt 1. Independently checked report SHA256 `c7e3f27846a4d76c449f0e4d07a0e5fdf066e64725c3d6b31d34ae2a9931e36f` and equality with separate provenance JSON.
- Executable SHA256 `5e560cd2e10ecbd27761b98e8d91fda4cb752329b5c748877972bed48f023586`. Prepared `7b7c734f79c76e6e5b5559a54a37f932a898a8a9a3de3259d8ddf02f760b4f8d`; Reference `59343c55dec42e08544280af2e019be66d6cf2cb4c6911b17253d1b4f4a9c5f7` (file SHA256). Native 44100 Hz stereo, 8783999 frames, serial. Internal full Amount. Independent M16 ceiling 0 dBTP.
- Initial PCM `d883b8db96ce9ad8f9631ae1a4f163e3b31f07265119ca6f777ef8d86b33b492`; initial typed graph `fc1d0f740e4675db0f598fbcfc1fa1ff9d913c4f188c95bbd856c7080cd9b561`, six ordinary nodes.

## Measured outcomes (raw percent, not UI rounded)

| Action | Total | Tonal | Dynamics | Stereo | Loudness | Terminal |
|---|---:|---:|---:|---:|---:|---|
| Joint | 1.2426976388179134 | 0.25135457112295256 | -0.096201567694786938 | 4.5651764901371461 | 0.25046106170634186 | actual_numerical_pass |
| Sequential Tonal | 1.2426976388179134 | 0.25135457112295256 | -0.096201567694786938 | 4.5651764901371461 | 0.25046106170634186 | no_candidate, unchanged Fixed |

Joint added one ordinary node (6 -> 7), actual M13 27 bindings, proximity, M16, protected and stereo PASS. Peak -2.163 dBTP. Accepted PCM `0673892eabfb1188c1cd47f44d51ace09346f86fd582c2376d99cc1fd1335cc1`; accepted typed graph `74b0470469f1e4ccb97b96bba5964e67945b3aaeee6e522f92d02867057f1752`. Sequential unchanged, archive reopened identical PCM and typed graph. QTest 3 passed, 0 failed, 321309 ms overall.

Joint search wall 166400 ms (originals 22.5 s, Fixed 12.1 s, search 131.8 s). 8 additive/0 existing seeds; 10 total calls including fresh: 8 seed, 1 IDIR, 1 fresh; 9 measured, 4 admissible. First admissible 40.523 s after screening began; seed wall 105.701 s, IDIR wall 12.280 s, fresh 13.244 s. IDIR 2 passes, 0 accepted changes, stop code 1. M13 originals 22412 ms and actual processed measurement 13134 ms. Sequential search wall 110300 ms; 6 additive/0 existing seeds, 6 measured, 0 admissible, no fresh replay or IDIR. No companion pairs. These are single-run observations, not a performance envelope.

## Closure disposition

Actual positive musical Joint and controlled Sequential positive witnesses, plus musical Sequential negative with exact Fixed continuity, are distinct architectural evidence. Musical Sequential did NOT Apply, and all four domain comparability does not imply good match. The low score and absence of existing-instance seeds on this musical pair are explicit future optimization targets; do not tune the algorithm or loosen protections to secure a closure threshold. No new expensive replay for startup-only changes if source identity and Product gates hold. PE0 must still record final activated SHA and evaluate Product results; memory peak, repeated serial/parallel measurements and fully reproducible cross-engine receipt parity are not established by this report. Retain these as outstanding PE0/PE3/PE4 evidence, not as false completed claims. Do not equate this evidence with FQ or physical listening acceptance.

See [Pluggable Engine ADR](L3_ADR_AUTOMATCH_PLUGGABLE_ENGINE_20261203.md). Freeze after Product/default activation succeeds; then extract versioned host/engine interfaces without algorithm changes.

Exact archived machine-readable evidence: [CI180 manifest](evidence/ci180-mixed-ordinary-endpoints.json), original 2622 bytes with CRLF, SHA256 `ab54c0e1915dcfb305f98597cf5e43f2f2f16d19e68025b46eaf2f1e525ea720`, Git blob `6bac06c50b153d701a2d2e3b7f68b6a72908e7b9`. Store the manifest only, not the WAVs. This avoids dependence on an expiring Actions artifact for future PE3 comparison.

## Successor checkpoint — CI180 Product / CI181 activation

CI180 Product job 144544328079 completed SUCCESS, including six native sample rates and blocked transport fallback, on the same candidate as the musical witness. Routing and Music Replay completed SUCCESS. Product artifact [15768737087](https://github.com/casaferla/RGS-MasterLab/actions/runs/47187694165/artifacts/15768737087) (NON-FQ). No physical listening claim.

CI181 activation candidate `f209c081f2c5666d61feffa53f8758fcb34f81da` (10 commits, 13 files; fast-forward from dd1169d2f08e882f59df98308960bd903e0a3de1, zero divergence) is running [47194540824](https://github.com/casaferla/RGS-MasterLab/actions/runs/47194540824), workflow #193. Routing PASS, Product in progress, all music jobs skipped by the explicit product-only profile. The exact numerical source identity recorded by the predecessor permits carrying the CI180 functional music witness forward, but the normal-start Product gate must still pass before the qualified V1 source is pinned. Do not equate this checkpoint with PE0 complete.

## PE0 evidence capture plan (pre-freeze, no solver changes)

- When CI181 is terminal, verify exact candidate, all required Product steps and normal-start/explicit legacy recovery witnesses; record artifact provenance, executable hash and the engine/host source identity. If RED, diagnose only the failing step and keep the previous candidate; do not freeze or extract from an unqualified default.
- Pin the qualified source commit, retain CI180's archived manifest unmodified, and separately label carried-forward musical evidence versus freshly measured Product evidence. Capture the controlled positive existing/mixed Sequential fixtures and the negative musical Sequential result, including original pair, accepted Fixed and archive identity. A no-candidate result must not be relabeled as Apply.
- For PE0/PE3 performance qualification, use an unchanged V1 build, pinned fixtures and identical region/rate/graph, resource profile, seed/order, caps and hardware context. Record actual evaluation calls, fresh replay reserve, wall time and process peak memory. Collect repeated serial and parallel trials with order counterbalanced; retain every trial, warm/cold state, failures and unsupported observations. Establish performance acceptance band from baseline variability before examining a refactored engine; do not use CI180's single runtime as a threshold. Reuse these runs for the later PE4 comparison rather than launching a separate redundant campaign. A qualified functional source pin is distinct from a complete performance envelope.
- Only after functional activation passes, begin PE1 with the source-audited host/evaluator boundary. Keep shared official metrics, DSPs, ownership, protections and independent Apply outside replaceable engines; no tuning, main merge, FQ, or DLL interface.

## Functional freeze — CI181 terminal PASS

Qualified source: `f209c081f2c5666d61feffa53f8758fcb34f81da`, pinned by [checkpoint/l3-engine-v1-functional-20261203](https://github.com/casaferla/RGS-MasterLab/tree/checkpoint/l3-engine-v1-functional-20261203), exact ref identity independently verified. [CI181](https://github.com/casaferla/RGS-MasterLab/actions/runs/47194540824), workflow #193: routing 144568859217 and Product 144569037306 terminal SUCCESS. Every executed Product step PASS, including normal installed cold smoke, direct UI capture, seven ordinary DSP editors/bypass/archive, direct existing and shared mixed Sequential, six native rates/fallback, legacy compatibility. Music was intentionally skipped; CI180 musical observations remain carried-forward witnesses, not new CI181 measurements. Artifact [15771111768](https://github.com/casaferla/RGS-MasterLab/actions/runs/47194540824/artifacts/15771111768), name RGS-L3-Win64-INTEGRATED-NONFQ-193-f209c081f2c5666d61feffa53f8758fcb34f81da; diagnostics 15771985033. Executable digest for CI181 not yet independently inspected. Physical acceptance and FQ remain separate.

Functional freeze permits PE1 source-preserving extraction. PE0 repeated runtime/memory envelope is still outstanding and must be obtained from the pinned V1 rather than from refactored builds; reuse it during PE3/PE4. No tuning or relaxed gates. Do not treat the modest musical Joint or negative musical Sequential as quality qualification.
