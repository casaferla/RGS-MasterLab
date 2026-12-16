# Engine V3 — AM-QA01 G/H: shared-budget hybrid and musical efficiency protocol
2026-12-16 | DEVELOPMENT ONLY, NOT FQ
Parent F 21671d99e13ea741dea63fe079d4f5f9e146ae71. PO authorizes autonomous continuation without intermediate approvals, but preserves Single-Writer and HOLD. Focused CI100 2da6f90d6d706d7be95dbd1d2cd4d56a2d3ead7f / run 49782708907 frozen. No native promotion, no new CI, no architecture selection. This is initial research protocol and independent abstract scheduling test.

## G: prior evidence must be reused
Read exact CI100 docs/architecture/ENGINE_V3_ACTIVE_OPERATOR_STATE.md. CI042 qualified hybrid V2/V3 Tonal bank up to two seeds, common measured seed Jbalanced screen, cap5 plus one fresh, actual 4 claims. Both synthetic winners initial V2 lineage. One case V3-only final lower than hybrid, showing initial seed score is not a guarantee of best trajectory. CI044 optional diversity-first yielded same final as winner-only with one additional claim in both synthetic fixtures; no demonstrated benefit, do not repeat or promote it without new hypothesis. Existing CI061 Pareto diagnostics, CI096 equal-loudness cohort and CI099 terminal actuator results retained. Full multidomain V2.1/V3 hybrid not selected or qualified.
Compare V2.1 iterative, V3 predictive and hybrid on SAME authenticated original Fixed, graph/permissions, target and native gates. Use common max cap and report realized claims, actual renders, successful receipts, final replay. One invocation-scoped budget, reserve one fresh, dedup exact graph identity in exact context, no free rejected renders. Shared prefix only if exact receipt and context authenticated and counted; charge common prefix once within a hybrid invocation, but independently match accounting in comparator arms. Keep each lineage original coordinate anchor and strict in-lineage total comparator. Cross-lineage ranking only common measured Jbalanced on exact shared population, no cross-anchor penalty comparison. No architecture decision before CI100 private low-headroom terminal comparison. Compare winner-only vs diversity only if new multidomain evidence warrants a predeclared arm. Any changed selector is a separate research arm, not canonical V2 mutation.

## Executed independent G model
10006/10006 JS abstract nomination scheduler tests PASS (6 explicit cases and 10000 random banks). Deterministic two-source round robin over already-legal proposals with exact context and graph keys; cap minus one reserved replay, dedup, no invented nominees. This is NOT a host claim implementation, does not render or qualify audio, does not model adaptive refinement or select a winning engine. Source order is a provisional nomination hypothesis, not a chosen policy. Actual rejected evaluations still charged per B.
```js
function schedule(a,b,cap,reserve,ctx){
 if(!Number.isInteger(cap)||!Number.isInteger(reserve)||reserve!==1||cap<=reserve)return null;
 const inputs=[a,b],offset=[0,0],seen=new Set(),out=[];
 while(out.length<cap-reserve){
  let progressed=false;
  for(let k=0;k<2&&out.length<cap-reserve;k++){
   while(offset[k]<inputs[k].length){
    const p=inputs[k][offset[k]++];progressed=true;
    if(p.ctx!==ctx||!p.legal||typeof p.id!=="string"||!p.id||seen.has(p.id))continue;
    seen.add(p.id);out.push({id:p.id,origin:k});break;
   }
  }
  if(!progressed)break;
 }
 return out;
}
const p=(id,legal=true,ctx="X")=>({id,legal,ctx});
const eq=(a,b)=>JSON.stringify(a)===JSON.stringify(b);let pass=0;
for(const [a,b,cap,res,expected] of [
[[p("a"),p("b")],[p("c"),p("d")],4,1,[{id:"a",origin:0},{id:"c",origin:1},{id:"b",origin:0}]],
[[p("a")],[p("a"),p("b")],3,1,[{id:"a",origin:0},{id:"b",origin:1}]],
[[p("a",false),p("b")],[p("c",true,"Y")],5,1,[{id:"b",origin:0}]],
[[],[],2,1,[]],
[[p("a")],[p("b")],1,1,null],
[[p("a")],[p("b")],3,0,null]]){if(!eq(schedule(a,b,cap,res,"X"),expected))throw Error("fixture");pass++}
let seed=20261216;const rand=()=>((seed=(Math.imul(seed,1664525)+1013904223)>>>0)/4294967296);
for(let n=0;n<10000;n++){
 const make=()=>Array.from({length:Math.floor(rand()*20)},()=>p(String(Math.floor(rand()*16)),rand()>.2,rand()>.15?"X":"Y"));
 const a=make(),b=make(),cap=2+Math.floor(rand()*16);const out=schedule(a,b,cap,1,"X");
 const legal=new Set([...a,...b].filter(x=>x.legal&&x.ctx==="X").map(x=>x.id));
 if(out.length!==Math.min(cap-1,legal.size)||new Set(out.map(x=>x.id)).size!==out.length||out.some(x=>!legal.has(x.id))||!eq(out,schedule(a,b,cap,1,"X")))throw Error("cap/identity");
 pass++;
}
console.log(pass);
```

## H: musical and efficiency evaluation predeclared
Keep independent holdout sealed. Current private data and QA01 are development only; no external mastering engine output is normative truth. Use frozen development cohort for paired comparisons, separate same-content and cross-content references, preserve programme clustering (multiple arms/profiles of same song not independent samples). Compare T/D/S at common feasible actual final LUFS (existing +/-0.05 LU policy) and distinct L/TP feasibility study, reject unsafe/incomparable observations explicitly. For musical preference add level-matched blind listening only after actual audio available; do not infer quality from score. Report negative and null cases, failed attempts, actual score/target decomposition, per-family evidence and exact PCM replay. No sample size or superiority threshold selected from one pair; no independent corpus exposure.
Efficiency: phase times originals/Fixed/search/fresh and actual render vs analysis, claims vs observed render counts, wall vs aggregate worker time, cache-hit/miss and retained evidence memory, predictor-only work and native reanalysis, median/range paired per programme; report warm/cold separately, same hardware/profile, no uncontrolled speed claim. Reuse authenticated original/native evidence already computed by CI100 where exact ownership/generation/graph and analysis definitions match. Reuse exact host receipts only within authorized scope; no approximate cache substitution, no skipping fresh replay. Early stop only as a later opt-in matched-budget experiment with predeclared condition and exact verified quality/safety consequences. No blanket decision to reduce render cap. No actual timing or listening measurements performed here.

## Hard boundary and continuation
A–F initial preproduction completed, G nomination protocol/model and H evaluation plan prepared. All native integration and qualification remain pending. PO-confirmed HOLD forbids focused code promotion/new CI and requires unchanged private CI100 pilot before architecture decision. Next actual evidence: V3-010 BandLab Selective Runner_100 terminal online, native TXT plus summary.json. Do not select G architecture or alter registered engines before that evidence. No background execution. Preserve main, AutoHeal, V2, Single-Writer, Runner_100. Remaining design refinements are possible in future turns, but do not claim native progress from documentation. Consolidate coherent native implementation/qualification lot only after HOLD is explicitly resolved; preserve existing four-job gates and CI economy policy.
