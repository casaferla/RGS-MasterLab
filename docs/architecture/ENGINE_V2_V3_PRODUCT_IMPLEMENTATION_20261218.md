# Engine V2.1 / V3 product implementation

Date: 2026-12-18 · Status: DEVELOPMENT ONLY / NOT FQ

## Ownership and promotion hold

The Product Owner authorized selective import from the qualified V3 research refs into a separate product staging branch. The current implementation writer owns `staging/engine-v2-v3-product-no-ci-20261218`. This is the only branch this writer may modify in this epoch.

The research lane remains read-only to this writer: `engine-v3/focused` is frozen at `2da6f90d6d706d7be95dbd1d2cd4d56a2d3ead7f`, `engine-v3/integration` at `c0fecfc63793a3bacd5f38e3311e4d40df39750d`, and draft PR #103 remains open and untouched. Pino is relay/verifier, not a second writer.

The PO's decision releases only the HOLD on selective import into product staging. Promotion to the focused product PR, merge to `main`, FQ, deployment, changing the default engine, and physical listening remain on HOLD pending their respective explicit gates. Canonical V2 remains the reference/fallback; V1 remains available. All unrelated HOLDs, including AutoHeal, O2-P1, holdout and Single-Writer constraints, are unchanged.

## Implementation order

Follow the handoff's lots rather than importing the historical branch wholesale:

1. Common host-owned diagnostics: bounded, opt-in B2 lifecycle evidence and additive A4 native Gold decomposition. Keep receipts, budget, DSP, safety, selection, fresh replay and Apply authority host-owned.
2. Adapt the qualified V2.1 iterative and V3 predictive strategies to the current registry/host dispatch. Keep them explicitly selectable and experimental; default/fallback remains canonical V2.
3. Add an optional hybrid only after both adapters use the same invocation budget, authenticated receipts and final host validation.
4. Consolidate reusable local tests and an anonymized PC batch harness. No private audio paths, hashes or PCM in shared output.

No whole-branch merge or cherry-pick is authorized. A4 output is diagnostic only and unavailable on a failed identity/population parity check; it cannot change the canonical score. B2 never fabricates causes or turns unknown into a measured refusal. Each strategy remains subject to native qualification, M11/M16, immutable receipt checks, fresh replay and all existing product gates.

## Current checkpoint

The common B2 attempt trace and additive A4 diagnostic Gold ledger are integrated on product staging. Product-only CI run [50363452413](https://github.com/casaferla/RGS-MasterLab/actions/runs/50363452413) passed on exact commit `1017c488ba97ee400b198e44f61cfa29e2e26bce`; this qualifies that Product CI scope only, not FQ or promotion. That repair adds public analysis/audio/DSP include roots to the portable test target; its binary and the Product build/install smoke passed in that run.

At the `1017c488` checkpoint, V2.1/V3 registry adapters, the hybrid and cumulative local harness were still pending. Subsequent product-staging work added qualification-only adapters; V2/default selection, Apply authority, serialization and all HOLDs remain unchanged. PR #103 remains a read-only research draft (`engine-v3/focused` → `engine-v3/integration`); research CI100 is evidence only for its exact research SHA, never product integration.

The portable trace test in CI674 was built with `NDEBUG`, so its `assert` checks were disabled: that run is not evidence that those assertions passed. The correction uses always-active checks and adds signed worsening-Gold cases. The native mixed-search entry point now accepts optional trace and Gold outputs; CI675 exercised the V2 trace through the selected native fixture. Neither change alters candidate selection or authority.

Product-only [CI675](https://github.com/casaferla/RGS-MasterLab/actions/runs/50373506240) passed at exact SHA `5495b9752d7068ed915079416bf36b555eab01dc`, including the Release portable test with active checks. Music Replay and the other non-Product jobs were skipped. Later changes are not covered by CI675.

The subsequent Dynamics diagnostic checkpoint records actual Compressor producer stages and Transient Shaper preflight/reduction stages and availability from the seed bank. The mixed host exposes these facts optionally, and `RGSML_L3_CANONICAL_OWNER_TRACE=1` logs them without audio or paths. No bank or unobserved reduction remains explicitly unknown; absence from the bank is not a measured later scheduling, admission or ranking refusal. Full B2 coverage of those subsequent exclusions remains pending.

The following B2 work records producer-reported duplicate and budget-excluded entries separately from issued host evaluations, preserving unknown when no cause was observed. Family metadata describes the producer request, not the complete candidate graph; in particular, an empty existing-instance request does not prove a processor is absent. Identity fingerprints remain available when bounded identity retention truncates an unissued candidate. The Release trace checks passed locally, and the host header passed a syntax check with locally extracted Qt 6.4 headers. The added native fixture has not been run: the local full-fixture syntax attempt was killed for memory, and those headers are not the CI toolchain. This work is not covered by CI675 and does not complete B2, strategy integration or Product qualification.

Commit `b5e8e31f` added qualification-only V2.1, V3 and hybrid host adapters and explicit environment opt-in. Product-only CI [50391664471](https://github.com/casaferla/RGS-MasterLab/actions/runs/50391664471) built Release but the native gate terminated with Windows access violation `0xC0000005` after the QualificationSeed witness. The exact faulting instruction was not captured. Commit `7dfd8216` moved the large host strategy proposal behind immutable shared ownership and added guided V2.1 scheduling; Product-only CI [50393443781](https://github.com/casaferla/RGS-MasterLab/actions/runs/50393443781) then passed on that exact SHA, including the native gate and full Product-only job. This is consistent with reducing common result-object stack footprint, but does not establish the access violation's precise cause or qualify the new strategies. Commit `0d300a7f` adds native host/receipt/fresh-replay witnesses for V2.1, V3 and hybrid; its Product-only qualification is pending. The portable Release test and focused native geometry probe passed locally; the native bridge headers passed a Qt 6.4 syntax check. These are development-only results; default V2 and all promotion, Apply and physical gates remain unchanged.

Product-only CI [50396180009](https://github.com/casaferla/RGS-MasterLab/actions/runs/50396180009) on exact SHA `a9da00d1a98a4f82cdd7138f251289f8363269c5` passed its early QML focus gate, then failed compiling `test_l3_m10_p2_real_native_product_job.cpp`: the witness named `OriginalPreparedReferenceNativeFacts` in the `canonical` namespace, but the type belongs to `l3_automatch`. The later `find_if` and undeclared-name diagnostics are parser cascades from that signature error; the new native witness did not execute. The first correction used the existing `a::OriginalPreparedReferenceNativeFacts` type.

Product-only CI [50397236304](https://github.com/casaferla/RGS-MasterLab/actions/runs/50397236304) on exact SHA `90603f2a1645077afd4c535f979497878ba373e8` then failed compiling the same test: `ProductNativeOnePassSpec` was also incorrectly qualified inside `canonical`; it belongs to the enclosing `l3_automatch` namespace. The resulting parser and undeclared-name diagnostics are cascades, and the witness again did not execute. Both signature types now use their enclosing `a::` namespace; this correction is pending a new Product-only CI and changes no strategy, test gate, owner, or authority.

Product-only CI [50397976250](https://github.com/casaferla/RGS-MasterLab/actions/runs/50397976250) on exact SHA `d735481f37cd9fa3f5498b2c5f424e6dee24d461` compiled the Product target successfully but failed the early native witness before the V2.1/V3/hybrid helper ran: `canonical_gain_fixture_draft` used singleton-only `draft()` on the expanded ordinary graph, so `experimentalAnchor` was unavailable. The helper now uses existing `draft_by_instance()`, which supports the exact preserved instance identity on expanded graphs. No engine behavior or gate was changed; the native witness still awaits a passing Product-only run.

Product-only CI [50399121842](https://github.com/casaferla/RGS-MasterLab/actions/runs/50399121842) on exact SHA `3a701757de0661e1e9b6df006bdcec863370ac4a` passed compilation and exposed the next fixture precondition: its experimental anchor changed only Input Gain, while `seed_strength_coordinates` correctly returns only changed/activated legal axes and the strategy witness requires a companion axis. The witness now builds a neutral activated PEQ plus the measured Input Gain change under explicit qualification-only permissions, preserving the common host evaluator and bounded budget. This is still pending Product-only execution; no default or Apply authority changes.

Product-only CI [50400300486](https://github.com/casaferla/RGS-MasterLab/actions/runs/50400300486) on exact SHA `75c0e76baf72dec498cb898ee62d9aaf73710b1d` compiled and passed the earlier fixture preconditions, then the native V2.1 witness failed its combined result assertion. The check is split into named invariants (host result, summary reconciliation, evaluation count, cap, fresh replay, verified proposal, and no Apply authority) so the next attempt reports the precise failed condition. No strategy acceptance condition has been relaxed.

Product-only CI [50401236564](https://github.com/casaferla/RGS-MasterLab/actions/runs/50401236564) on exact SHA `99e320fdaf4d016c3d1716afe20c36bfac79f896` passed compilation but `run_native_search_experiment` returned no result for V2.1. The next run observed zero issued evaluations, zero receipts and zero trace events, so the wrapper exited before recording a host trial. The fixture now also reports trace invocation and the engine/budget/context/Fixed preconditions to localize that early return. No product algorithm or acceptance gate is changed.

## PO addendum and subsequent queue

The Engine lot also includes adaptive multidomain sequences (including a second Tonal pass after Loudness), MBEQ Research/Product, diagnosis of candidates worsening Gold versus local/global/Fixed, B2 Compressor/Transient Shaper exclusions, budget/early-stop behavior and reporting when the reference is unreachable. These are implementation and evidence obligations, not completed features. A failed or budget-limited search alone is not proof that a reference is unreachable; preserve measured context, native admission, independent fresh replay and existing permissions. Do not infer exclusion reasons from an absent seed.

Use [CI668](https://github.com/casaferla/RGS-MasterLab/actions/runs/50335672277) on `88a59953b2bac3412569170129c43bc077272691` as a non-FQ baseline only: Product and RP strict-FP Linux passed, while Music Replay and the native music matrix were skipped. It does not qualify subsequent Engine changes or prove a musical benchmark result.

After Engine plus addendum: Overtone ZIP, then AM-QA/Local QA Runner, then one artifact. All remain pending; their requirements, evidence and existing HOLDs must be respected. No CI merely to receive this addendum.

