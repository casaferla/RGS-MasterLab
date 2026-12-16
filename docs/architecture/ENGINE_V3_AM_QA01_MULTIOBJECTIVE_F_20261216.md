# Engine V3 — AM-QA01 F: measured-only multiobjective audit
2026-12-16 | DEVELOPMENT ONLY, NOT FQ
Parent E d769b411198e0e915dfe3f63cf9543047af136a5. PO-confirmed autonomy/no-CI preproduction; focused CI100 2da6f90d6d706d7be95dbd1d2cd4d56a2d3ead7f / run 49782708907 frozen.

## Preserve canonical objective and scope
Read exact CI100 app/src/internal/l3_m10_frozen_target_objective.hpp eb6176dbf6b364a08c88a1eddcb7a81150219e00; l3_canonical_diagnostic_total.hpp cb8593090ddb9edb6982dd0c4ace631bc85bf3f2; l3_canonical_search_final_choice.hpp 27f91444794955e8b8857e8c46c0a9a05efe3fda. Existing balanced score uses per-corrective-domain scale max(1,Fixed loss) and mean scale; compare candidate domain losses on identical corrective population. Strict final refinement compares quantized total AND strictly smaller balanced loss, using same authenticated original seed coordinates; anchor-dependent penalties prohibit naive cross-lineage total comparisons. Seed screen uses balanced target; actual hard safety outside score. No change of weights or comparator.
For same exact authenticated invocation, define measured-only diagnostic Pareto archive in loss space. A dominates B if A<=B in every comparable required dimension and strictly lower in at least one. Reject different population/mask/coverage/Fixed, nonfinite, unavailable, nonadmitted evidence; no silent projection onto surviving dimensions. Keep exact ties as distinct candidate identities unless actual graph dedup authority says duplicate. Separate raw target, normalized target, Gold proximity, complexity and margin; diagnostic front not necessarily same objective as final comparator. Use Gold vector only where baseline/comparison population and policy allow comparison. An admitted point can be dominated on target vector but win on full total due to different penalties; report without overriding existing winner. Diagnostic only: do not eliminate search paths, change budget, selection, early-stop or safety. No preference weights inferred from single QA example.
CI061 already has read-only Pareto diagnostics; inspect/reuse actual fixture before adding anything. Proposed extension is complete bounded measured candidate archive and evidence for excluded/noncomparable rows, not a second solver.

## QA01 descriptive example
Joint global Gold scores T .0044, D 1.1547, S -.0319, L 97.7379; arithmetic mean 24.716275. Sequential rounded global T 6.15, D 1.82, S 23.42, L 46.83; mean 19.555 (rounding explains variation). In reported four-dimensional score space neither vector dominates the other: sequential better T/D/S, joint better L. This is descriptive only, not a shared Fixed target-cost ranking or proof of authenticated Pareto archive membership. Separate invocations, different retained graph, unknown exact populations. The numerical tradeoff motivates explicit balance reporting, not forced equal improvements.

## Executed independent tests
10007/10007 PASS in JS, seven deterministic fixtures and 10000 random finite nonnegative four-dimensional sets. Checked strict dominance, tradeoff, equality, exclusion of unsafe/different context, empty, NaN and negative, permutation invariance, every dominated point dominated by at least one frontier point. Abstract complete four-domain measured-loss model, no native or audio tests. Reproduce:
```js
const eligible=(p,ctx)=>p.ctx===ctx&&p.admitted===true&&p.v.length===4&&p.v.every(x=>Number.isFinite(x)&&x>=0);
const dominates=(a,b)=>a.v.every((x,i)=>x<=b.v[i])&&a.v.some((x,i)=>x<b.v[i]);
const front=(xs,ctx)=>{const a=xs.filter(x=>eligible(x,ctx));return a.filter(x=>!a.some(y=>dominates(y,x))).map(x=>x.id).sort()};
const p=(id,v,admitted=true,ctx="same")=>({id,v,admitted,ctx});
const a=p("a",[1,2,3,4]),b=p("b",[1,2,3,5]),c=p("c",[2,1,3,4]),d=p("d",[1,2,3,4]),bad=p("bad",[0,0,0,0],false),other=p("other",[0,0,0,0],true,"different");
let pass=0;for(const [xs,expected] of [[[a,b],["a"]],[[a,c],["a","c"]],[[a,d],["a","d"]],[[a,b,bad,other],["a"]],[[bad,other],[]],[[a,p("nan",[NaN,0,0,0])],["a"]],[[a,p("negative",[-1,0,0,0])],["a"]]]){if(JSON.stringify(front(xs,"same"))!==JSON.stringify(expected))throw Error("front");pass++}
let seed=20261216;const rand=()=>((seed=(Math.imul(seed,1664525)+1013904223)>>>0)/4294967296);
for(let n=0;n<10000;n++){const xs=Array.from({length:1+Math.floor(rand()*20)},(_,i)=>p(String(i),Array.from({length:4},()=>Math.floor(rand()*15))));const f=front(xs,"same"),f2=front([...xs].reverse(),"same");if(!f.length||JSON.stringify(f)!==JSON.stringify(f2))throw Error("invariance");const kept=xs.filter(x=>f.includes(x.id));if(xs.some(x=>!f.includes(x.id)&&!kept.some(y=>dominates(y,x))))throw Error("transitivity");pass++}
console.log(pass);
```
F initial diagnostic math preproduction complete; exact receipt adapter, masks and native tests pending. Native ranking unchanged. Next G/H predeclare shared budget and evaluation plan, not architecture selection.
