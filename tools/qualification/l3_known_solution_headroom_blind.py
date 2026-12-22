"""A-H blind bounded seed experiment. Fixed source/reference, equal budgets."""
import argparse
import json
from pathlib import Path
import tempfile
from l3_known_solution_pilot import env_for, run, attest_generation, attest_oracle, attest_blind, ARMS
from l3_music_replay_provenance import sha256_file
from l3_public_music_v2 import rows

# Both cases have Loudness residual in the existing known-solution bank.
# The compressor oracle is Stereo-rejected; do not call it fully attainable.
CASES=("compressor","gain-stereo-p2")
HEADROOM=(0.,3.,4.,6.)
NATIVE_CAP=28
PREFIX_CAP=4

def attest_headroom(report,generation,oracle,h):
    result=attest_blind(report,generation,oracle,native_cap=NATIVE_CAP)
    witnesses=rows(report,"Headroom blind: ")
    if [r.get("arm") for r in witnesses]!=list(ARMS):
        raise ValueError("missing matched headroom budget witness")
    for row in witnesses:
        arm=row["arm"]
        if float(row["attenuation"])!=h or row["combined_cap"]!="32" or row["gain_authority"] not in ("0","1"):
            raise ValueError("wrong headroom policy")
        prefixes,replaced,calls=(int(row[k]) for k in ("prefixes","replaced","native_calls"))
        if not (0<=replaced<=prefixes<=PREFIX_CAP and 0<=calls<=NATIVE_CAP and prefixes+calls<=32):
            raise ValueError("headroom budget exceeded")
        if calls!=result["arms"][arm]["counts"]["calls"]:
            raise ValueError("unreconciled native calls")
        if (h==0 or row["gain_authority"]=="0") and (prefixes or replaced):
            raise ValueError("unauthorized headroom intervention")
        result["arms"][arm]["headroom"]=dict(prefixes=prefixes,replaced=replaced,
            gain_authority=row["gain_authority"]=="1",combined_calls=prefixes+calls)
    return result

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for key in ("exe","source","reports"):
        parser.add_argument("--"+key,type=Path,required=True)
    args=parser.parse_args()
    exe,source,reports=(p.resolve() for p in (args.exe,args.source,args.reports))
    reports.mkdir(parents=True,exist_ok=False)
    identity=sha256_file(source)
    result=dict(schema="rgsml.headroom-blind/1",source_sha256=identity,
                executable_sha256=sha256_file(exe),cases=[],authorizes_apply=False,
                native_cap=NATIVE_CAP,prefix_cap=PREFIX_CAP)
    with tempfile.TemporaryDirectory(prefix="rgsml-ah-blind-") as work:
        for i,case in enumerate(CASES):
            reference=Path(work)/f"{i}.wav"
            generation=attest_generation(run(exe,env_for("generate",source,reference,case),reports/(case+"-generation.txt")),case)
            ref_hash=sha256_file(reference)
            oracle=attest_oracle(run(exe,env_for("oracle",source,reference,case),reports/(case+"-oracle.txt")),generation)
            record=dict(case=case,generation=generation,oracle=oracle,conditions=[])
            result["cases"].append(record)
            for h in HEADROOM:
                env=env_for("blind",source,reference)
                env["RGSML_L3_KNOWN_SOLUTION_BLIND_HEADROOM"]=str(h)
                report=run(exe,env,reports/(case+f"-headroom-{h:.0f}.txt"))
                evidence=attest_headroom(report,generation,oracle,h)
                if sha256_file(source)!=identity or sha256_file(reference)!=ref_hash:
                    raise ValueError("source/reference changed")
                record["conditions"].append(dict(attenuation=h,**evidence))
                (reports/"manifest.json").write_text(json.dumps(result,indent=2,allow_nan=False),encoding="utf-8")
    print(json.dumps(result,indent=2,allow_nan=False))
    return 0
if __name__=="__main__":
    raise SystemExit(main())
