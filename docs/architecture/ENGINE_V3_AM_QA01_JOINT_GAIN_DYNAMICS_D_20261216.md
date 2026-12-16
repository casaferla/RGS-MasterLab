# Engine V3 — AM-QA01 D: joint Gain–Dynamics–Limiter preproduction
2026-12-16 | DEVELOPMENT ONLY, NOT FQ
Parent C 1427fddb2b7692ed833a607e75469e1706834750. PO-confirmed autonomy and unchanged no-CI HOLD. Focused CI100 2da6f90d6d706d7be95dbd1d2cd4d56a2d3ead7f / run 49782708907 frozen.

## Existing qualified evidence, avoid duplicate CI
Read CI100 exact docs/architecture/ENGINE_V3_ACTIVE_OPERATOR_STATE.md CI096–100 receipts. CI096 three private development cases x four arms, all verified, cap8, common +/-0.05 LU, slight predictive advantage 0.872/1.466/1.928% residual vs iterative. CI097 preventive attenuation -3dB with translated compressor/DEQ thresholds recovers final losses/LUFS/peak to numerical precision in three synthetic programmes, no P2. CI098 nine synthetic placement arms with small differences, no P2. CI099 same expanded graph neutral second Gain, 12/12 fresh verified, terminal wins 5/6 within-engine comparisons with relative changes below .1%, predictive wins A/C, iterative wins B. CI100 private V3-010 terminal online comparison pending. Do not select architecture, add limiter to those earlier findings, or duplicate existing qualification. Original Runner_100 and local pilot commands unchanged.

## QA01 sequential Loudness feasibility
Reported rounded Fixed LUFS -15.46, TP -1.685 dBTP; final Gain-only -13.83 LUFS, TP -.086 dBTP; reference -11.79 LUFS. Ideal linear gain to target from Fixed +3.67 dB; maximum optimistic headroom to unity +1.685 dB (not actual project's independent ceiling). Pure linear gain would reach approximately +1.985 dBTP, excess relative to unity 1.985 dB. From final output residual +2.04 LU, ideal predicted TP +1.954 dBTP. These estimates assume fixed measurement membership/linear scaling; actual target, ceiling, gates, PCM and membership not available. Not evidence of optimal limiter gain or causal seed failure. L01 target alone cannot determine L02/L03 or full score. A dynamics-shaping or nonlinear limiting hypothesis may be necessary to attain both constraints, but safety and musical utility require real rendering. Do not guarantee feasibility at exact desired loudness.

## Independent mathematical witness
For ideal static compressor in dB, transfer C(x;t,r,k) with threshold t, ratio r, knee k depends on over-threshold x-t. Thus C(x+g;t+g,r,k)-g=C(x;t,r,k). Exact real-arithmetic equivariance; native time-state, floors, thresholds, sidechain routing, saturation, gating and rounding are separate. Untranslated threshold does not generally preserve result. Executed independent JS double 36225 grid checks: thresholds -36/-18/-6, ratios 1/1.25/2/4/10, knees 0/6/12, shifts -12/-3/0/3/12 dB, x -80..0 step .5. Max translated residual 7.105427357601002e-15 dB; maximum untranslated discrepancy 10.800000000000004 dB. This checks an ideal transfer, not actual RGS compressor, DEQ, limiter or audio. Reproduce:
```js
function comp(x,t,r,k){const v=x-t;if(k===0)return v<=0?x:t+v/r;if(v<=-k/2)return x;if(v>=k/2)return t+v/r;return x+(1/r-1)*(v+k/2)**2/(2*k);}
let count=0,maxerr=0,maxUntranslated=0;
for(const t of [-36,-18,-6])for(const r of [1,1.25,2,4,10])for(const k of [0,6,12])for(const g of [-12,-3,0,3,12])for(let x=-80;x<=0;x+=.5){
 const a=comp(x,t,r,k),translated=comp(x+g,t+g,r,k)-g,untranslated=comp(x+g,t,r,k)-g;
 const err=Math.abs(a-translated);maxerr=Math.max(maxerr,err);maxUntranslated=Math.max(maxUntranslated,Math.abs(a-untranslated));if(err>1e-12)throw Error("translation");count++;
}
console.log(count,maxerr,maxUntranslated);
```

## D native experiment design (not launched)
Two distinct comparisons, do not mix:
1. Equal-loudness TDS shape optimization at common feasible anchor target: matched Input vs terminal pre-limiter gain, neutral unused actuator, identical original Fixed and budgets, no hidden post-limiter gain. Existing CI100 private pilot first. Compare actual residual and cost, not synthetic proof.
2. Joint L/D/TP feasibility at Amount-derived target with P2 present/absent/bypassed. Proposed candidate set: gain-only headroom-limited, existing/added P2 as authorized, Gain+P2 Drive, compressor/DEQ/TS with jointly adjusted gain and P2; candidate families nominated with common host budget and typed legal placement. If P2 permitted, keep ceiling/margin exactly; independent M16 ceiling never relaxed. Compare actual L01, L02, L03, D01..D12, T/S collateral, protection, final score, render/claim counts, independent replay. Separate unable to hit equal LUFS from worse TDS; do not score incomparable arms as if matched. No extra uncharged renders, no assumed gain compensation law for nonlinear chain. Measure actual compression/limiting response; sample clipping or guessed dBTP cannot serve as M16 witness. Budget and target remain predeclared, external master loudness not normative. No tuning to single QA01 pair or private holdout. 
D arithmetic/experiment design preproduced, native/pilot results are hard dependency for placement/hybrid architecture selection. Continue E/F analytical preproduction where possible; preserve HOLD for all native promotion and private pilot-dependent decisions.
