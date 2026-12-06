"""A-H native oracle: separate known-graph qualification, not blind solver."""
import argparse
import json
from pathlib import Path
import tempfile
from l3_known_solution_pilot import env_for, run, attest_generation, matched_pcm, frozen_distances, distance_recovery
from l3_music_replay_provenance import sha256_file
from l3_public_music_v2 import rows, sha, scores

CASES=("stereo","dynamic-eq","compressor")
HEADROOM=(0.,3.,4.,6.)

def attest(report,case,generation):
    fixed=matched_pcm(report,generation)
    if report.count("Headroom native oracle complete: four conditions, unchanged Fixed, no search")!=1 or "V2 AB arm=" in report:
        raise ValueError("missing isolation witness")
    result=[]
    fd=frozen_distances(report,"AB-fixed")
    for row in rows(report,"Headroom native oracle: "):
        h=float(row["attenuation"])
        if row["case"]!=case or h not in HEADROOM:
            raise ValueError("wrong case or headroom")
        terminal=row["terminal"]
        if terminal not in ("graph_refused","unavailable","admissible","rejected"):
            raise ValueError("unknown terminal")
        record=dict(row)
        if terminal in ("admissible","rejected"):
            flags=("peak_pass","protected_pass","stereo_pass")
            if not sha(row.get("pcm")) or row.get("exact_pcm") not in ("0","1") or any(row.get(k) not in ("0","1") for k in flags):
                raise ValueError("invalid native oracle evidence")
            if (row["exact_pcm"]=="1")!=(row["pcm"]==generation["reference"]) or (terminal=="admissible")!=all(row[k]=="1" for k in flags):
                raise ValueError("native oracle reconciliation")
            role=f"AH-{h:.0f}"
            record.update(scores=scores(report,role),metric=distance_recovery(fd,frozen_distances(report,role)))
        result.append(record)
    if [float(r["attenuation"]) for r in result]!=list(HEADROOM):
        raise ValueError("incomplete or duplicated conditions")
    return dict(fixed=fixed,conditions=result)

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for key in ("exe","source","reports"):
        parser.add_argument("--"+key,type=Path,required=True)
    args=parser.parse_args()
    exe,source,reports=(p.resolve() for p in (args.exe,args.source,args.reports))
    reports.mkdir(parents=True,exist_ok=False)
    identity=sha256_file(source)
    result=dict(schema="rgsml.headroom-native-oracle/1",source_sha256=identity,
                executable_sha256=sha256_file(exe),cases=[],authorizes_apply=False,blind_search_executed=False)
    with tempfile.TemporaryDirectory(prefix="rgsml-ah-oracle-") as work:
        for i,case in enumerate(CASES):
            reference=Path(work)/f"{i}.wav"
            generation=attest_generation(run(exe,env_for("generate",source,reference,case),reports/(case+"-generation.txt")),case)
            ref_hash=sha256_file(reference)
            env=env_for("oracle",source,reference,case)
            env["RGSML_L3_KNOWN_SOLUTION_HEADROOM_ORACLE"]="1"
            evidence=attest(run(exe,env,reports/(case+"-headroom-oracle.txt")),case,generation)
            if sha256_file(source)!=identity or sha256_file(reference)!=ref_hash:
                raise ValueError("source/reference changed")
            result["cases"].append(dict(case=case,generation=generation,**evidence))
    output=json.dumps(result,indent=2,allow_nan=False)
    (reports/"manifest.json").write_text(output,encoding="utf-8")
    print(output)
    return 0
if __name__=="__main__":
    raise SystemExit(main())
