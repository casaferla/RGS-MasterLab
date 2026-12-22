# MBEQ V2 implementation contract — 2026-12-07

PO decision: V2 only MBEQ-specific predictive evolution; V3 is a future separate engine. CI281 diagnostic evidence: 24/32-cap candidates admissible, Tonal20.70/23.87%, vs qualified six-cap control8.75%. No more fixed-pair tuning. See L3_PO_PRODUCT_CONVERGENCE_MANDATE_20261206.md.

## Lot 1 — shared DSP kernel (this promotion)
- New distinct value type MultiBandEqParameters (1–32 ordered typed bands, nonnil unique IDs, immutable vector). Ordinary PEQ retains its 1–6-band schema and validation unchanged.
- Distinct MultiBandEqModule, descriptor type rgsml.dsp.multiband-eq, algorithm 1.0.0, schema rgsml.dsp.multiband-eq.parameters/1.0.0. Reuses exact causal PEQ coefficient, state, sample processing, failure and reset machinery. No separate approximation DSP, no default-chain changes.
- Shared response evaluator retains PEQ scalar display convention (not a channel transfer for mixed routing). New tests: 32 ordered bands vs six PEQs in cascade at 44.1/96k, stereo and mixed routing, disabled bands, exact PCM equality and reset/127-frame ragged blocks, response tolerance and settling; invalid capacities/IDs/descriptors. Existing PEQ tests run alongside. CI [music=product-only] [dsp=mbeq] focuses changed kernel and Product, no new music campaign.
- Standalone DSP only. Do not register a selectable Product module until registry/codec/render/project/owner/UI all support it. No FQ/main.

## Subsequent lots, with independent qualification
2. Ordinary registry and typed payload/codec, execution binding, owner/global band identity, exact graph hashing/cache, project round-trip (legacy PEQ byte stability, unknown schema fail closed), rendering and Apply authority. Audit every variant visitor and type switch; do not extend frozen package-v1 by accident or make unsupported graph silently bypassed.
3. Editable selected-band UI, add/remove/select/previous/next and response graph selection, per-band routing/enable/filter/frequency/gain/Q/slope, bypass, ordinary module lifecycle. Nondefault; no 32 banks of controls.
4. V2 proposal generator: move D2 constrained fit and authenticated D10 proxy out of test harness; adaptive 6/24/32 cap and complexity preference; owner-allocated band/instance identities, exact insertion response, one or few existing budget slots, domain permissions; preserve native seeds. Generalize measured peak-only recovery via actual ceiling excess and scalar legal gain only when linear path verified; use candidate-local protected backoff/sensitivity and fresh requalification; do not copy .95 or -.35 constants from CI281. No unrelated DSP predictor expansion.
5. Contrasting public pairs + Product Joint/Sequential/Apply/persistence/preview/GUI, same official score, budget and guards, actual admitted yield and latency. Final user listening on historical WAVs; not certified until completed. Engine V3 later, not blocking V2 closure.
