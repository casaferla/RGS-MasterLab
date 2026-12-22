# AutoMatch — developer-swappable engine: handoff V1 → V2
Date: 2026-12-04. Internal C++ source-level milestone; Windows x64; no FQ.

## Immutable references
- Original functional V1: checkpoint/l3-engine-v1-functional-20261203, f209c081f2c5666d61feffa53f8758fcb34f81da.
- Modularized V1: checkpoint/l3-swappable-engine-v1-20261204, beaa63c1020d3d0d95e9ed96ac05b753e36da082.
- CI188 Product and PE4 deterministic parity: https://github.com/casaferla/RGS-MasterLab/actions/runs/47234200384 ; Windows artifact 15789198586 (NON-FQ).
- Evidence: evidence/ci186-engine-ab-serial-audit.json, evidence/ci187-engine-ab-parallel-audit.json, evidence/ci188-engine-pe4-closure-audit.json.
- External runtime loading (PE5–PE7), DLL/EXE and integrated compiler remain on hold. Do not implement without explicit PO approval.

## Where to develop the strategy
Paths below are relative to app/src/internal/. This is a source-level seam, not a single-file binary plugin. The V1 entry headers delegate to existing reusable algorithms; follow their include/call dependencies rather than copying all of Product.

| Entry | Responsibility |
|---|---|
| l3_canonical_engine_v1_mixed_seeds.hpp | Existing/additive candidate generation and ordering; build_engine_v1_mixed_seeds |
| l3_canonical_engine_v1_analytical_bank.hpp | Analytical seed math; derive_engine_v1_analytical_bank |
| l3_canonical_engine_v1_search.hpp | Search entry; run_engine_v1_search delegates to l3_canonical_search_experiment.hpp (seed screen, optional rounds, IDIR) |
| l3_canonical_engine_v1_final_adapter.hpp | Adapt measured historical search result to EngineFinalProposal |
| l3_canonical_search_final_choice.hpp | Current V1 final diagnostic choice |
| l3_canonical_engine_qualification_existing_seeds.hpp, l3_canonical_engine_qualification_seed.hpp | Independent native qualification examples without the V1 analytical bank or IDIR; not production-selectable |

## Contract to preserve
l3_canonical_engine_seed_contract.hpp: EngineSeedRequest; immutable captured baseline, rate, corrective domains, ceiling, budget, permissions, project IDs, P2 policy.
l3_canonical_engine_search_contract.hpp: EngineSearchRequest v1; baseline, candidate stream, Fixed cost, budget, permissions, corrective domains, ceiling, optional L01 target. Synchronous borrowed references. Evaluate and Coordinates are host callbacks; cancellation/parallel/preview are admitted invocation services. The current result SearchExperiment is still V1-shaped. Keep an adapter or extend the internal contract explicitly; do not make a new solver fabricate an IDIR ledger.
l3_canonical_engine_final_proposal.hpp: EngineFinalProposal contains measured anchor/candidate graphs with receipt lookup keys plus coordinate inventory. The host resolves these and independently recomputes totals. Neither engine nor proposal can authorize Apply.

## Host remains invariant
Keep original PREPARED/REFERENCE and last accepted Fixed graph semantics, native analyzer and DSP implementations, owner/generation, resource admission, independent protections M11/M16, exact graph permissions and identity, host budget and receipt store, independent replay, M12/M13 Apply, history/project persistence and M17 export unchanged. Relevant host files include l3_canonical_native_bank.hpp (admitted geometry/allocations), l3_canonical_host_seed_output.hpp, l3_canonical_host_trial_evaluator.hpp, l3_canonical_host_trial_budget.hpp, l3_canonical_host_receipt_store.hpp, l3_canonical_host_native_receipts.hpp, l3_canonical_host_engine_result_shape.hpp, l3_canonical_host_final_assessment.hpp and l3_canonical_fresh_native_replay.hpp. Retain protected/user DSP state, allowed topology, cancellation, stale evidence rejection and no silent fallback.

## Developer swap / rebuild procedure
1. Start a research branch from the modularized V1 checkpoint; preserve the checkpoint and default V1. Only the active writer may integrate changes under Single-Writer Epoch.
2. Develop V2 strategy in separate source headers, with explicit version/identity and a contract adapter as necessary. For an isolated replacement experiment, a compatible strategy may replace the implementation behind the existing V1 entry seam on the research branch; do not mislabel it as qualified V1 or overwrite the frozen source.
3. For coexistence with a distinct selectable V2, extend l3_canonical_engine_registry.hpp (descriptor/resolve/dispatch), dispatch and final proposal adapter in l3_canonical_native_search_experiment.hpp, generation in l3_canonical_mixed_ordinary_native_search.hpp and admitted Product route in l3_canonical_qt_diagnostic.hpp. Audit scheduled/recovery selection too. Existing checks explicitly restrict Product and parallel execution to V1; alternative engines are qualification-only. A distinct V2 Product route needs explicit policy and testing, not a blanket removal of V1 guards. The V1-shaped result/readiness contract remains an integration constraint; no claim that an arbitrary new algorithm can be plugged in with a one-file edit.
4. Rebuild Windows x64 using the existing CMake/Qt 6.8.3/MSVC 2022 Release configuration in .github/workflows/l3-integrated-windows-artifact.yml. Keep exact SHA/build provenance. Run existing portable registry tests and real native fixtures. For same-logic changes use [music=product-only] where sufficient; focused musical qualification profiles are engine-ab-serial and engine-ab-parallel. Avoid additional complete musical campaigns for documentation.
5. Compare candidates with identical WAV hashes, range, sample rate, starting graph, official metrics/protections, attempt budget (and separately wall cap), runtime/resource mode and runner. Preserve all outcomes, including negative/no candidate; only compare signed official scores and actual Apply evidence. The two A/B profiles currently compare modularized vs original V1; using them for a mathematically different V2 requires a comparator that allows different outcomes while preserving safety/measurement checks, not the current strict V1 parity gate.
6. Retain V1 as default; choose a different engine only before dispatch, once authorized and qualified. Restore by explicitly building the checkpoint or reselecting V1 in a future admitted multi-engine developer build. No automatic fallback mid-search.

## Acceptance and residual scope
CI182–185 preserved functional musical parity. CI186/187 matched serial/parallel V1 builds retained actual endpoint outcomes, signed scores, PCM and observed ledgers, with median wall overhead +2.43%/+2.73%; working set +0.48%/-2.87%, within provisional engineering tolerances. Two samples per arm; different runners across profiles; not statistical generalization. CI188 exact deterministic absent-P2 fixture: two seed evaluations, two IDIR evaluations (one accepted), distinct selected/fresh receipts, same numerical population and fresh PCM. Both report hashes and ZIP digest independently verified. These establish internal source-level modularization on the exercised scope, not normalized musical graph equivalence or every exploratory receipt identity; physical PO acceptance and FQ remain open.
The next research phase may develop V2 on the qualified host, with these limitations visible. No further code changes to close the current developer-only milestone; new V2 implementation/selection must earn its own tests. No main merge or FQ.
