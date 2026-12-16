# Engine V3 — AM-QA01 A2: Gold proximity decomposition specification
2026-12-16 | DEVELOPMENT ONLY, NOT FQ
Continuation of A1 66ada8729f5d9d7d9c6ba69dc8e2913de8d9ecd3. Focused CI100 2da6f90d6d706d7be95dbd1d2cd4d56a2d3ead7f / run 49782708907 remains frozen. HOLD_PRIVATE_TERMINAL_PILOT unchanged. A2 arithmetic prototype and specification only; no native implementation, qualification or Product changes.

## Source seam and authority
Verified at CI100: l3_m08_native_gold_proximity.hpp blob af6ab3718d0cff08939d23f4fadd3e76c203164e and engine_v3/native_binding_ledger.hpp blob 039240357161836b0d5c625f45024d9263941529. The existing target ledger is not sufficient by itself: it projects M10 target and M11 guards, whereas Gold scoring uses the original authenticated P/G comparison population even for protected/unrequested-for-correction components. Reuse measured AuthenticatedPairSlot input and native Gold reporting. Do not construct population from eligible M10 rows, infer unsupported values, or render again. Separate original global and scoped requested masks. Bind source identity/generation/receipt at host boundary; diagnostic never Apply.

## Exact decomposition
For ordinary comparable domain, a_i and b_i are component mass times original paired support times Huber4-v2 standardized Prepared-Gold and Candidate-Gold losses respectively. A=sum a_i, B=sum b_i. E=sum effective weights, same P/G and C/G population. Native distances Dp=sqrt(A/E), Dc=sqrt(B/E), q=Dc/Dp. Score S=100*(1-q). Algebraic per-component pp g_i=100*(a_i-b_i)/(A*(1+sqrt(B/A))). Sum equals S in exact arithmetic. Positive/negative contributions are signed, not percentages of the achieved score; zero total may contain large opposing contributions.
For binary64 implement a branch avoiding B/A, A*B, and multiplication of raw loss by 100:
if q<=1: g_i=100*((a_i-b_i)/A/(1+q))
else: g_i=100*(((a_i-b_i)/B)*(q/(1+q))*q).
Use q from authoritative native distances and check finite arithmetic, including final GUI pp. B=0 supported in first branch, A=0 ordinary invalid. Sum with compensated summation and compare to independently obtained canonical score; do not overwrite or redistribute residual discrepancy. Prototype tolerance is 1e-9*max(1,abs(S)) + 64*machine_epsilon*sum(abs(g_i)); engineering starting point for audit only, not a safety tolerance or qualified native threshold. Fail diagnostic if nonfinite/unreconciled, retain original authoritative result. Consider overflow-safe tolerance accumulation during native implementation; do not let an infinite tolerance pass. Preserve native accumulation order when calculating A/B/E and compare native distances/coverage. Extreme arithmetic outside representable score is a diagnostic refusal, not clipping.

## Output contract
Per row: binding and source IDs, definition identity, domain/group, component ordinal and selector, population identity, transformed P/G/C coordinates (native units where available, no inverse guessing), scale/deadband, configured mass, original support, effective weight, status, a_i/b_i, g_i or null. Preserve unsupported/zero-support rows with no fabricated loss; protected flag is annotation, not an exclusion. Aggregate by binding/group/domain in original order. Domain: configured/effective mass, coverage, A/B, native Dp/Dc, original canonical reason/raw score, pp sum, reconciliation error, completeness. Explicit policy already-close gives 100 without invented additive pp; close departure, missing required evidence, insufficient coverage, invalid distance, unrequested and partial must remain distinct. Global complete: each requested-domain pp sum divided by number requested; carry any policy override separately, do not claim all-global additive reconstruction if a policy row is not decomposable. Partial global diagnostic is not GUI achieved. Preserve request and amount separately. Target/Fixed residual, prediction and safety ledger remain independent namespaces.

## Executed independent arithmetic prototype
Python binary64, deterministic random seed 20261216, Decimal precision 80. 22 named cases PASS: unchanged, ideal, regression, mixed cancellation, mixed improvement, tiny baseline, huge ratio, large losses, near cancellation, exact coverage .60, nextafter below .60, zero coverage, missing candidate, close remain, close departure, zero baseline ordinary, unrequested, nonfinite, zero support retained, coverage above one, mismatched population, nonzero loss at zero support. For 10000 random nonnegative weighted-loss pairs with 1..259 rows, base magnitude 10^uniform(-140,140), relative magnitude 10^uniform(-100,100), unit total support (last weight adjusted to close sum), all ordinary cases reconciled. Max abs(sum(g)-S)/max(1,abs(S)) 6.9752456642558556e-15. Max abs(S-DecimalOracle)/max(1,abs(DecimalOracle)) 7.126881439565715e-15. Example A=3,B=3 with rows a=[1,2],b=[2,1] gives -16.6666667,+16.6666667 pp, total zero. Huge ratio A=1e-300,B=1e300 yields finite score about -1e302. This is post-loss arithmetic only, not a test of authentic feature extraction, native receipt, C++ floating point, all domain/GUI branches, or actual audio. The standalone prototype used explicit close/missing flags; it did not derive them from native feature values. Reproducible core test:
```python
import math, random, sys
from decimal import Decimal, localcontext
def decompose(a,b,E):
    A,B=sum(a),sum(b)
    q=math.sqrt(B/E)/math.sqrt(A/E)
    S=100*(1-q)
    if q<=1:
        g=[100*((x-y)/A/(1+q)) for x,y in zip(a,b)]
    else:
        g=[100*(((x-y)/B)*(q/(1+q))*q) for x,y in zip(a,b)]
    return S,g
rng=random.Random(20261216)
maxerr=maxref=0
with localcontext() as ctx:
    ctx.prec=80
    for _ in range(10000):
        n=rng.randrange(1,260)
        base=10**rng.uniform(-140,140)
        ratio=10**rng.uniform(-100,100)
        a=[base*rng.random() for j in range(n)]
        b=[base*ratio*rng.random() for j in range(n)]
        w=[1/n]*(n-1); w.append(1-sum(w))
        S,g=decompose(a,b,sum(w))
        assert all(map(math.isfinite,g)) and math.isfinite(S)
        error=abs(math.fsum(g)-S)
        assert error<=1e-9*max(1,abs(S))+64*sys.float_info.epsilon*math.fsum(abs(x) for x in g)
        A=sum(map(Decimal.from_float,a)); B=sum(map(Decimal.from_float,b))
        oracle=float(100*(1-(B/A).sqrt()))
        maxerr=max(maxerr,error/max(1,abs(S)))
        maxref=max(maxref,abs(S-oracle)/max(1,abs(oracle)))
print(maxerr,maxref)
```

## Next native qualification and A3
Trace native D01-D12 producers/selectors/support definitions, distinguish short-term distribution and windowed RMS reducers, transient event population and spectral spread/correlation. Then implement opt-in read-only Gold decomposition at native receipt boundary, share canonical Gold computation where possible without changing output, check independently against measured_ui_reporting, include negative and special cases and matched actual PCM replay on both OS. No source modification or focused promotion under current private terminal HOLD; no redundant CI. QA01 exact contribution remains unknown until actual per-binding evidence becomes available. No tuning to a single pair, safety relaxation, Main/AutoHeal/V2 changes or holdout exposure.
