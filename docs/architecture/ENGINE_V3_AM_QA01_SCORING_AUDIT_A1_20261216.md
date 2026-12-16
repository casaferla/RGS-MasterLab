# Engine V3 — AM-QA01 A1: exact Gold proximity versus search objective
2026-12-16 | development evidence only | not FQ
Continuation of A0 c3f68847b9b4ecdee46bdfe00dbd7d6b981f7219. Focused CI100 remains 2da6f90d6d706d7be95dbd1d2cd4d56a2d3ead7f / run 49782708907. HOLD_PRIVATE_TERMINAL_PILOT remains. No source changes, no promotion, no new CI.

## Verified paths and blob parity CI560 vs V3-CI100
All paths relative to app/src/internal, identical blobs:
- l3_m08_native_gold_proximity.hpp af6ab3718d0cff08939d23f4fadd3e76c203164e
- l3_m08_frozen_proximity_reporting.hpp 5c41501e6ff6abc545c1aded95174374c7df3d96
- l3_automatch_measured_ui_reporting.hpp 0cc82783e72c4653e91c0c72bb6e026c84925e18
- l3_canonical_actual_product_numerical.hpp 8324c65490523d450a4857467e5cc9d2b94bbbd9
- l3_canonical_diagnostic_total.hpp cb8593090ddb9edb6982dd0c4ace631bc85bf3f2
- l3_canonical_idir_evidence.hpp 401b5ba3680c764d400b555633c8bfecccfb403f
- l3_canonical_search_final_choice.hpp 27f91444794955e8b8857e8c46c0a9a05efe3fda
- l3_canonical_margin_cost.hpp 58832c82fe60f3bc8a03b5e9712fe4b6c15708d0
- l3_canonical_attempt_observation.hpp 162d00cf115999c819006e2565b73c9171c475b2
automatch_view_model.cpp and l3_canonical_native_qualification.hpp differ between builds; relevant Gold proximity/target cost calls checked in both. No claim entire implementation identical.

## Actual independent measurement chain
measure_actual_product validates readback identity/digest against fresh replay, binds current original definitions, independently analyzes actual retained PCM, assembles 27 native bindings, checks M13 accepted/fresh binding and requested proximity conformance and observed safety. All-domain global_reporting is independently calculated with all four requested flags true against original PREPARED and REFERENCE, not last Fixed. AutoMatchViewModel::global_actual_match checks actual passes then uses measured_ui_reporting; raw diagnostic "Global actual scores" uses same reporting. Scoped actual scores and global scores are distinct.

## Exact Gold score
For each domain, component mass m_i/n_i and paired support q_ij define w_ij. For valid positive-support original comparison components let a=weighted Huber4-v2 loss of (Prepared_z-Gold_z)/scale, b=corresponding candidate loss. P=sum(a), C=sum(b), E=sum(w). Configured denominator includes unavailable mass. Coverage E/configured >=0.60, current authoritative population, candidate completeness and finite nonnegative distance required. Dp=sqrt(P/E), Dc=sqrt(C/E). For ordinary comparable case score=100*(1-Dc/Dp)=100*(1-sqrt(C/P)). NO clipping raw negative. If original all within frozen deadbands and candidate also close, score=100 by policy; if original close and candidate departs, score unavailable. Zero initial ordinary distance invalid. No fabricated zero for missing. All requested comparable -> global achieved equal mean; partial conditional mean exists internally but not published as complete GUI Total. No exclusion of protected components merely because protected in M10; original Gold comparison is not corrective target. Amount affects target display, not Gold distance definition.

QA01 joint score implies (ordinary branch; rounded input, constant comparison population) remaining Dp fraction and remaining Gold loss:
T 0.999956 / 0.999912001936; D 0.988453 / 0.977039333209; S 1.000319 / 1.000638101761; L 0.022621 / 0.000511709641. Gold loss improvement percentages .0087998 / 2.2960667 / -.0638102 / 99.9488290. Not Jtarget/Jbalanced values. No attribution of actual per-feature effects without actual population. Exact QA values not reconstructible from aggregate scores alone.

## Search objective and acceptance are separate
M10 target uses Amount-derived desired coordinates and corrective mask, removes protected components from loss (not coverage), then Jbalanced relative to original Fixed. IDIR diagnostic = Jbalanced + .02*reference_distance (typed coordinate distance). Strict refinement requires diagnostic reduction > minimum AND lower Jbalanced. Full canonical diagnostic total = Jbalanced + .02*reference_distance + .01*delta_complexity_cost + sum(domain_margin_penalties). Margin per domain is maximum .25*min(1,protected_excess/soft_margin)^2 over relevant protected components, hard protected verification prerequisite. choose_final_diagnostic selects refined only if q1e9 quantized total strictly decreases AND balanced target strictly decreases; tie retains seed. Host authenticates receipts, identity and coordinate anchor. Peak/stereo/protected gates separate, no safety tradeoff. This traces final seed/refined comparison, not every generator/dispatch/initial seed ranking. No proof that penalties caused observed lack of benefit.

## Proposed exact additive Gold decomposition (diagnostic only)
For ordinary comparable P>0, same authenticated population and E, define component contribution in percentage points:
g_ij = 100*(a_ij-b_ij)/(P*(1+sqrt(C/P))).
Then sum(g_ij) = 100*(1-C/P)/(1+sqrt(C/P)) = 100*(1-sqrt(C/P)) = canonical score. Positive improvement, negative worsening. Aggregate by binding and group, retain configured/eligible counts, masses, scales, raw/native coordinate identity, baseline and candidate loss, and original coverage. Implement numerically stable checked form; sum with declared tolerance and independently compare native reporting (not a replacement for existing score). Policy already-close branches must explicitly carry policy override, no invented additive contribution. Missing/partial evidence must retain reason. Global per-binding contribution divide by number of comparable requested domains only in complete report. No candidate rendering or private PCM required for receipt projection.
Arithmetic sanity check on synthetic three-row input only: a=[.05*2.71^2,.05*2.26^2,1.5], b=[.05*.94^2,.05*.94^2,1.8]. P=2.122585, C=1.88836, score=5.67868415538; additive pp [7.83160187551,5.12045295599,-7.27337067612], sum=5.67868415538. This is a standalone arithmetic check, not a native CI witness or model of QA01.

## A2/B next acceptance
Extend existing read-only ledger with Gold loss pairs/contributions separate from target residual ledger, exact per-binding and group reconstruction and explicit special reasons. Source reducers/selection populations (notably D01/D03/D04/D07-D12) must be traced to native producer before naming exact quantiles/spreads. Test baseline unchanged, ideal, regression, cancellation between positive/negative bindings, robust tail, mixed/zero support, exact 60% boundary, missing candidate, all-close remain/leave, unrequested and partial/global, extreme numeric, independent native replay. For candidate lifecycle use existing AttemptObservation (already carries peak, stereo and protected reasons, native distances/coverage for measured candidates) and explicit predispatch reasons. Reconcile native receipt identity, no duplicate render, no new admission authority. Require native compilation and four-job gate after HOLD released; do not pretend arithmetic checks qualify C++.
No modifications to objective, safety, current DSP, UI or runner. Need future QA export of exact Gold per-binding data and relevant candidate receipts on PC to explain observed case. No external master ground truth, no tuning to one pair; independent holdout remains sealed.
