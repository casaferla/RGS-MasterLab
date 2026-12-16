# Engine V3 — AM-QA01 E: multiscale Tonal nomination preproduction
2026-12-16 | DEVELOPMENT ONLY, NOT FQ
Parent D c84c0874150fd46948c4d95df3b0d1b7268b44ba. No native promotion/CI, HOLD_PRIVATE_TERMINAL_PILOT unchanged, focused CI100 2da6f90d6d706d7be95dbd1d2cd4d56a2d3ead7f / run 49782708907 frozen.

## Existing source evidence
CI560 and CI100 identical blobs app/src/internal/l3_canonical_mbeq_v2_fit.hpp 0450791cd91e84e0d8b50162bdee4b876a62dacc, l3_canonical_mbeq_v2_d10.hpp a39f69298a17a4e90ca1554ddcf28cdbcd53c062, l3_m09_native_tonal_seed.hpp 39863525a1045ba64d080549b3fb4240f27d342a, l3_m09_native_eq_dictionary.hpp 0223b95f46be796df783fbf95026326a5f1c6ac7.
V2 MBEQ fit is whole-curve M20 prediction, not independent per-band correction; stereo BELL only, cap 1..32, conservative centers >=200 Hz and bass constraints, Q .35..4, deterministic initial spacing, full cascade coordinate updates, local center and Q refinements, penalty .0001*absolute gain. Adaptive default caps 6/24/32 and strength 1/.8/.6/.4/.2/.1; projected D10 and Tonal guard checks. A small measured improvement does not prove a defective predictor; ranking, admission, nominal strength, nonlinear placement and actual reanalysis may contribute.
Existing M09 PEQ dictionary ALREADY includes broad bells Q .35/.50/.707/1/1.4 and low/high shelves slopes .5/1 at eligible lower/upper log-grid thirds; native Tonal population smooths selected valid runs, requires three adjacent signed actions. Protected cells stay in fit with zero desired movement; no interpolation of missing support. Reuse this legal dictionary and existing full native predictor. Do not expand V2 BELL-only authority, relax bass safety or assume absence of shelves from all engines. Test broad/shelf proposal separately from narrow residual MBEQ, use legal PEQ where shelf authority exists. No extra strength or band cap by default.

## Proposed multiscale nomination-only transform
For each eligible contiguous run on exact canonical log-frequency grid, define weighted local average broad[i] with triangular weights (radius+1-distance)*paired support, and fine[i]=residual[i]-broad[i]. Missing, zero-support and protected components break runs; they have no nomination residual. This is a conservative prototype, not an optimal smoother or orthogonal decomposition. Radius in canonical grid cells (explicit 1/12 vs fallback 1/3 octave); choose physical bandwidth only with authenticated grid. Never pool separated valid runs or infer unsupported data. Full original population, feature weights, protection and native score unchanged. Broad nominations use low-Q/shelf dictionary, fine nominations use legal local bells; candidate family selection only after predicting entire composed cascade and actual measurement. Full measured cost includes protected cells and all original requested corrective features. No component-wise addition of predicted score. Same-budget comparison original V2 vs broad-only vs combined broad/fine nomination, preserve exact UUID/graph identity and count all renders. Test source/REFERENCE same-song and different-song, broad tilt, shelf, narrow peak/notch, sparse support, extreme bass/HF, off-domain effects. Do not tune on QA01 alone. Radius/support kernel a provisional engineering choice, no formal efficacy claim.

## Executed independent arithmetic
10004/10004 PASS, deterministic JS binary64, max abs reconstruction 1.7763568394002505e-15 dB. Four deterministic fixtures (constant, missing gap, protected gap, zero support), 10000 random arrays with random masks/weights/radius. Proves reconstruction/no cross-gap interpolation for the tested abstract model, not quality of EQ, native prediction, score or actual music. Reproducible:
```js
function split(rows,radius){
 const broad=rows.map(()=>null),fine=rows.map(()=>null);
 const eligible=x=>x!==null&&!x.protected&&x.support>0&&Number.isFinite(x.r)&&Number.isFinite(x.support);
 for(let i=0;i<rows.length;i++){if(!eligible(rows[i]))continue;let lo=i,hi=i;while(lo>0&&i-lo<radius&&eligible(rows[lo-1]))lo--;while(hi+1<rows.length&&hi-i<radius&&eligible(rows[hi+1]))hi++;let s=0,w=0;for(let j=lo;j<=hi;j++){let v=rows[j].support*(radius+1-Math.abs(j-i));s+=v*rows[j].r;w+=v;}broad[i]=s/w;fine[i]=rows[i].r-broad[i];}return {broad,fine};
}
const r=(v,s=1,p=false)=>({r:v,support:s,protected:p});
let pass=0,maxerr=0;
const test=(rows,rad)=>{const a=split(rows,rad);for(let i=0;i<rows.length;i++){if(!rows[i]||rows[i].protected||rows[i].support===0){if(a.broad[i]!==null||a.fine[i]!==null)throw Error("gap");continue;}const e=Math.abs(a.broad[i]+a.fine[i]-rows[i].r);maxerr=Math.max(maxerr,e);if(e>1e-12)throw Error("reconcile");}return a};
const constant=test([r(2,.2),r(2),r(2,.7)],2);if(constant.fine.some(x=>Math.abs(x)>1e-14))throw Error("constant");pass++;
const gap=test([r(2),null,r(-3),r(-3)],4);if(gap.broad[0]!==2||gap.broad[2]!==-3)throw Error("gap");pass++;
const protection=test([r(2),r(99,1,true),r(-3)],4);if(protection.broad[0]!==2||protection.broad[2]!==-3)throw Error("protected");pass++;
const zero=test([r(2),r(99,0),r(-3)],4);if(zero.broad[0]!==2||zero.broad[2]!==-3)throw Error("zero");pass++;
let seed=20261216;const rand=()=>((seed=(Math.imul(seed,1664525)+1013904223)>>>0)/4294967296);
for(let n=0;n<10000;n++){const a=Array.from({length:1+Math.floor(rand()*100)},()=>rand()<.12?null:r(24*rand()-12,rand(),rand()<.1));test(a,1+Math.floor(rand()*12));pass++}
console.log(pass,maxerr);
```
E initial arithmetic preproduction complete, native implementation and evidence pending. Continue F measured-only multiobjective analysis. No source changes, no CI, no holdout.
