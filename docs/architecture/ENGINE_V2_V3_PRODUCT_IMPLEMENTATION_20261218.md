# Engine V2.1 / V3 product implementation

Date: 2026-12-18 · Status: DEVELOPMENT ONLY / NOT FQ

## Ownership and promotion hold

The Product Owner authorized selective import from the qualified V3 research refs into a separate product staging branch. The current implementation writer owns `staging/engine-v2-v3-product-no-ci-20261218`, based on product SHA `88a59953b2bac3412569170129c43bc077272691`. This is the only branch this writer may modify in this epoch.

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

Live source check before implementation: product staging `88a59953b2bac3412569170129c43bc077272691`; PR #103 draft `engine-v3/focused` → `engine-v3/integration`; research CI100 is evidence for its exact research SHA only, not for product integration. The new product writer branch is unqualified and has no PR/CI. Do not infer product qualification from research CI100 or earlier product CI.

