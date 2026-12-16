# Engine V3 — AM-QA01 intake and canonical scoring audit A0
2026-12-16 | PO-approved continuation in chat 7 | DEVELOPMENT ONLY, NOT FQ

## Governance and provenance
Integrated AM QA build CI560 run 49610050303, exact 92ebd474496b4351dd12e5efa65d076340e972a2. V3 frozen focused CI100 run 49782708907 exact 2da6f90d6d706d7be95dbd1d2cd4d56a2d3ead7f: all four jobs independently confirmed success. Writer initially 7cc017ef06f229222524791355759c06e693eae6, one documentary commit ahead. User approved proceeding after revised A-H plan; interpret this as read-only audit and writer documentation while HOLD_PRIVATE_TERMINAL_PILOT remains. No focused promotion, main, integration, registered engine, AutoHeal, safety or independent holdout change. Runner_100 unchanged. No private asset identities, paths, hashes or audio committed.

## Evidence intake
One different-song source/reference pair, 44.1 kHz stereo. External BandLab mastering is not normative. Isolated T/D/S/L scores 4.64/0.51/10.95/97.74%. Total and isolated Loudness produced identical native PCM per PO report; total 24.7163, components .0044/1.1547/-.0319/97.7379. Times 155.2 vs 79.4 s. Arithmetic mean 24.716275, not proof of internal objective. Sequential T>D>S>L 19.55 total, 6.15/1.82/23.42/46.83; 597.3 s, 76 trials. Sequential loudness only gain, limiter bypass; isolated gain+limiter. No proof whether candidates were not generated, not dispatched, refused or lost. Manual width 65% changed .242 to .158 vs ref .156, but correlation distribution not fully matched. Manual compressor peak 1ms 2:1 -18 dBFS recovered about 41% global crest delta and 39% PLR delta, not canonical score. Gain+limiter recovered about 77% global crest delta but Dynamics score 1.1547%. Tonal MBEQ 29 bands, predicted loss 5.9377138 -> 5.1005681, measured score 4.6354%; incomparable quantities until objective and populations reconciled. Broad Bell and shelf probes demonstrate cross-domain coupling, not known canonical scores. Protected refusals and cost/zero accepted IDIR are observations not root causes. Numerical check pass is not musical efficacy. No tuning to this case, no blind holdout, no safety relaxation.

## A0 verified source
The following paths are byte-identical by Git blob SHA between CI560 and V3-CI100:
- app/src/internal/l3_m07_frozen_binding_projection.hpp a7a0c300dcb26a2b8dfb1a1470f9939cd81ca9ee
- app/src/internal/l3_m10_frozen_target_objective.hpp eb6176dbf6b364a08c88a1eddcb7a81150219e00
- app/src/internal/l3_robust_residual_loss.hpp 81715453e7f6d5d5b4154ce62868da4dbd6e5a14

M07 Dynamics nominal masses (sum 1):
| ID | feature | mass | transform | scale | deadband | share |
|---|---|---:|---|---:|---:|---|
| D01 | short-term loudness series | .15 | identity | 1 | .5 | thirds |
| D02 | LRA | .10 | identity | 1 | 1 | one |
| D03 | windowed RMS series | .075 | identity | 1 | .5 | one |
| D04 | local crest series | .075 | identity | 1 | .5 | thirds |
| D05 | PLR | .05 | identity | 1 | .5 | one |
| D06 | global crest | .05 | identity | 1 | .5 | one |
| D07 | transient contrast distribution | .1125 | identity | 1 | .75 | thirds |
| D08 | transient local crest distribution | .075 | identity | 1 | .75 | thirds |
| D09 | transient attack rise distribution | .0625 | log2 positive | .25 | .125 | thirds |
| D10 | spectral relative spread | .125 | identity | 1 | .5 | configured N |
| D11 | spectral absolute spread | .0625 | identity | 1 | .5 | configured N |
| D12 | spectral broadband correlation | .0625 | Fisher z | .25 | .05 | configured N |

Macro 50%, micro 25%, spectral 25%. D05+D06 only 10% nominal configured mass; effective loss share depends on support, eligibility, protections, residual magnitude and robust loss. M10 uses standardized residual r=(candidate_z-optimization_target_z)/scale, Huber4-v2 loss r^2 for abs(r)<=4 else 8*abs(r)-16. Component mass is binding mass divided by configured count, multiplied by paired native support. Coverage denominator retains full configured mass; required missing evidence invalidates candidate; coverage below .60 refuses corrective domain. Protected eligible support contributes to coverage, not residual numerator or denominator. Domain loss is supported unprotected weighted loss divided by corresponding residual mass. Raw Jtarget mean over corrective domains with nonempty residual loss, not the UI percentage. balanced_native_target_loss separately uses common Fixed losses F_d, s_d=max(1,F_d), and candidate losses C_d: Jbalanced=mean(C_d/s_d)*mean(s_d), with matching domain presence. This is the implemented ranking helper; actual complete selection and GUI mapping not yet traced. Do not equate any of these costs with displayed progress. Evidence already explains why two visible metrics cannot determine Dynamics score; exact 1.1547% remains unresolved. No weight change proposed.

## Existing reusable machinery verified at CI100
native_binding_ledger.hpp already projects all binding/component rows with canonical Prepared/Reference/Fixed/candidate/desired values, native observation, scale, support, mass, request/corrective state, protection, signed residual and protected excess; authoritative target cost and optional binding loss. It never authorizes Apply. l3_native_binding_residual_audit.hpp computes per-binding configured/eligible/protected/unsupported counts, weighted loss/mass, mean. l3_native_component_residuals.hpp reconciles eligible unprotected component sums with binding sums. Existing operator records CI011/012 and later native receipt projection show ledger work already started; do not rebuild. Exact transport and coverage of all rejected attempts, GUI score decomposition and actual native feature reducers remain to audit. Absence of rejection detail is unknown, not a guessed reason.

## A1/B acceptance plan (predeclared, no implementation yet)
Trace exact UI canonical score and source-feature reducers; separately trace actual ranking path, diagnostic penalties and safety. Preserve configured IDs, original comparison population, request/amount, support, target, all dimensions and original baseline/Fixed identity. Reconcile component -> binding -> domain -> UI and ranking independently with actual values; refuse missing/unsupported evidence rather than synthesize. Establish tests for robust tail, coverage below/at .60, protected-only, dropout, zero/near-zero baseline, mixed support, vector partitions, off-domain effects, and exact independent replay. Use synthetic known oracle and existing development cohort, then private QA export when PO PC available. No extra rendering merely to derive diagnostics from existing receipts; account any new actual renders. For pre-generation/dispatch rejection use explicit lifecycle reasons and canonical native guard results, distinguish budget/permission/cancellation/dedup/unsupported, unknown reason where no authoritative evidence. Candidate admitted but not selected retains score and tie rule. Preserve existing ledger authority and measured-only admissions. Do not infer causes for QA case from synthetic witness.

## Revised order and gates
A scoring explainability, B candidate lifecycle ledger (reuse existing), C module candidate coverage including compressor, stereo imager and limiter, D joint loudness/dynamics/TP and equal-level comparisons, E multiscale tonal prediction, F Pareto and constrained tradeoffs, G shared-budget hybrid V2.1/V3, H musical development/efficiency. Retain all CI100 regression gates and separate external targets, no production changes. Focused code HOLD remains pending private terminal pilot V3-010 Runner_100 summary and native TXT; the documentary audit can progress without PC. Revisit priority with integrative QA report; no architecture choice from single case.
