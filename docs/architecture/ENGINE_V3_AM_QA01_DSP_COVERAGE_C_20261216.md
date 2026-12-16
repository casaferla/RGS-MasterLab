# Engine V3 — AM-QA01 C: analytical seed coverage and independent arithmetic
2026-12-16 | DEVELOPMENT ONLY, NOT FQ
Parent B2 44cde612975565f252f2fcc7fb6a526bb3c6a93b. PO confirmed autonomous preproduction, no new CI. Focused CI100 2da6f90d6d706d7be95dbd1d2cd4d56a2d3ead7f / run 49782708907 frozen. HOLD_PRIVATE_TERMINAL_PILOT unchanged.

## Exact source evidence
CI560 92ebd474496b4351dd12e5efa65d076340e972a2 vs CI100 identical blobs, under app/src/internal:
l3_m09_native_macro_seed.hpp 133725a13913797e03f60782c73a6fda837a1186
l3_m09_p02_macro_reduction.hpp 51b13f85410f42255e9346a978d24ef673d24a77
l3_m09_native_micro_seed.hpp e480241908fd25d1b10f812cb2bc74eda5d44564
l3_m09_native_crest_probe.hpp 399b2763872a3687ce66fb761b6d552b9a2a2f69
l3_m09_native_stereo_seed.hpp a9ed3c2767e6e6e7fe3daf3d841d128f4cea4e0b
l3_m09_native_dynamic_seed.hpp 7801ec820747c2f1d47b0a03194f0270897c74f0
l3_m09_native_family_seed_bank.hpp af50b1166c9b18a7b0715dfe8f38c6f0065a6f3d
l3_m09_native_loudness_seed.hpp af85e7d963d0c42f7f2f65d4cc7eae1e2bcf8b12
l3_m09_p03_stereo_low_seed.hpp b43593b8a7ae276a77437cb48fdcff65392b5eb4

## Compressor coverage: concrete constraints
Frozen macro reducer D01..D06, one vote per distinct coherent group, D01 P10-P50 reverses orientation. Requested unprotected exact current components only; zero support and deadband no vote. Any expansion vote refuses strict reduction; fewer than 2 coherent groups refuses. Mixed-direction measured-search alternative only if explicitly enabled, contradictory_expansion and >=2 coherent groups. That alternative has conservative movement 1/3, NOT a measured optimal movement. Threshold from authenticated actual Fixed D03 RMS series with native membership/selector/count consistency; Type7 P75 minus half knee (6 dB knee). Seed ratio 1.25, 1.5 or 2 depending on movement; RMS detector, linked max or linked mean, 30 ms attack, 200 ms release, 50 ms RMS window, 5 ms lookahead, mix100, makeup0 (typed constructor). These are proposal anchors, not proof of optimal dynamics. QA01 short-attack Peak trials lie outside this initial analytical seed family; actual subsequent shape inventory may differ. Do not infer the invocation's mixed flag or cause of absent compressor without trace.
Proposed C coverage fixture: compare original analytical seed and separately labeled empirical Peak/RMS probes, matched legal parameter bounds, fixed same budget. Include D05/D06 improvement with contradictory D01..D04, grouped vector vs independent groups, supported/missing windows, protected rows, equal-loudness and safety. Preserve frozen analytical refusal; research probes require independent native evidence and explicit permission, not bypass of safety.

## Other family coverage
DEQ: requires exact Fixed spectral energy carrier, matching rate/grid/ordinal identity, actual target and guard; spectral prefix alternatives bounded. Not replaceable by mean PSD. TS: analytical D07..D09 needs exact event context; micro_reason preserved. Optional crest fallback D04/D06 votes is empirical, bounded 0.25..1 dB, not P04 evidence; opposing signed votes may refuse. Stereo: native seed uses authenticated insertion geometry, S01 broad and S05 selected low cutoff, positive Side/Mid log2 target, equal/opposite Mid/Side gains before clamps. Broadband mid clamp [-12,+12], side [-3,+1.5] dB. Mono endpoint separate, cannot synthesize Side from zero. Low modes OFF/LR12/LR24 at 80/120/200Hz; actual crossover and S02/S04/S06 constraints require native measurement. Distinct post-Side insertion evidence required; not infer from pre-Side measurements. Width-only scalar improvement is not complete S score. Gain: L01-only bounded +/-6dB, estimated peak and terminal_branch_requested are scheduling evidence, not actual safety or proof limiter candidate exists. B1 covers retained P2 paths. PEQ/MBEQ Tonal source audit reserved for E. Family availability does not equal rendered coverage.
C future fixed-budget matrix must include absent/active/bypassed/custom module, requested/corrective masks, exact vs missing analytic evidence, legal retained/additive paths, distinct proposals rather than duplicate UUIDs, per-family actual render and independent admission/nonwinner. Do not mandate use of a processor if no safe improvement. Coverage policy is a nomination policy, never a new score or protection exception.

## Executed independent arithmetic
13/13 checks PASS in JS, simplified group arithmetic, not native producer or actual audio. Ten macro group cases (two groups, vector counts once, D01 orientation, contradictory expansion, opt-in mixed, protected, zero support, missing exact, deadband, weighted), two threshold tests (P75-knee/2 and translation), one ideal stereo width check. Synthetic RMS [-30,-25,-20,-15] gives -21.75 dBFS threshold, +3dB uniform shift translates threshold by +3 dB. QA01 rounded width .242->.156 would require ideal ratio .6446281 and differential gain -3.81381535 dB, split Mid +1.90690768 / Side -1.90690768 dB, within frozen broadband bounds. This is a scalar ideal law, not actual Stereo Match score or native proposal. Need exact width endpoint, S01 z and actual insertion authority; no assumption S02-S06 improve.
Reproduction of simplified group checks:
```js
function macro(groups,allowMixed=false){
let count=0,sw=0,w=0,exp=false;
for(let g=0;g<6;g++){let positive=false,negative=false,gs=0,gw=0;
for(let j=0;j<groups[g].length;j++){let c=groups[g][j];if(c.protected||!c.requested)continue;if(!c.exact)return ["missing",0,null];if(c.support===0||Math.abs(c.delta)<=.5)continue;
let z=c.delta*(g===0&&j===0?-1:1);if(z<0){negative=true;exp=true;}else{positive=true;gs+=z*c.weight*c.support;gw+=c.weight*c.support;}}
if(positive&&!negative&&gw>0){count++;sw+=gs;w+=gw}}
if(exp)return ["contradiction",count,allowMixed&&count>=2?1/3:null];if(count<2)return ["insufficient",count,null];return ["ready",count,sw/w]}
const cell=(delta=0,extra={})=>({delta,requested:true,protected:false,exact:true,support:1,weight:1,...extra});
const groups=()=>[[cell(),cell(),cell()],[cell()],[cell()],[cell(),cell(),cell()],[cell()],[cell()]];
const cases=[
["two groups",g=>{g[4][0]=cell(2);g[5][0]=cell(2)},false,"ready",2,2],
["one vector not three groups",g=>{g[3]=[cell(2),cell(2),cell(2)]},false,"insufficient",1,null],
["D01 orientation",g=>{g[0][0]=cell(-2);g[4][0]=cell(2)},false,"ready",2,2],
["mixed contradiction",g=>{g[0][0]=cell(2);g[4][0]=cell(2);g[5][0]=cell(2)},false,"contradiction",2,null],
["opt-in mixed",g=>{g[0][0]=cell(2);g[4][0]=cell(2);g[5][0]=cell(2)},true,"contradiction",2,1/3],
["protected not vote",g=>{g[4][0]=cell(2,{protected:true});g[5][0]=cell(2)},false,"insufficient",1,null],
["zero support",g=>{g[4][0]=cell(2,{support:0});g[5][0]=cell(2)},false,"insufficient",1,null],
["exact missing",g=>{g[4][0]=cell(2,{exact:false})},false,"missing",0,null],
["deadband",g=>{g[4][0]=cell(.5);g[5][0]=cell(2)},false,"insufficient",1,null],
["weighted",g=>{g[4][0]=cell(2,{support:.5});g[5][0]=cell(4)},false,"ready",2,10/3]
];
let pass=0;for(let [n,set,m,r,k,v] of cases){let g=groups();set(g);let a=macro(g,m);if(a[0]!==r||a[1]!==k||(v===null?a[2]!==null:Math.abs(a[2]-v)>1e-12))throw Error(n);pass++}
const threshold=(a,k=6)=>{a=[...a].sort((a,b)=>a-b);const p=.75*(a.length-1),lo=Math.floor(p);return a[lo]*(1-(p-lo))+a[Math.ceil(p)]*(p-lo)-k/2;};
const rms=[-30,-25,-20,-15];if(threshold(rms)!==-21.75||threshold(rms.map(x=>x+3))!==threshold(rms)+3)throw Error("threshold");pass+=2;
const widthRatio=.156/.242,delta=20*Math.log10(widthRatio),mid=-delta/2,side=delta/2;
if(Math.abs(.242*10**((side-mid)/20)-.156)>1e-14)throw Error("MS");pass++;
console.log(pass);
```
No change to frozen formulas, no native test or CI. C initial coverage audit and probe design complete; native implementation and evidence pending. Continue D mathematical feasibility under HOLD.
