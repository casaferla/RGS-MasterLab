"""A-H physical preflight. No search, no Apply, no changed final ceiling."""
import argparse
import json
import math
from pathlib import Path
from l3_known_solution_pilot import env_for, run
from l3_music_replay_provenance import sha256_file
from l3_public_music_v2 import rows, one, sha

CASES = ("peq", "dynamic-eq", "compressor")
HEADROOM = (0., 3., 4., 6.)


def attest(report):
    source = one(report, "Headroom preflight source: ")
    if not sha(source.get("pcm")) or source.get("ceiling_db") != "0":
        raise ValueError("unbound source or altered ceiling")
    source_tp = float(source["true_peak_db"])
    if not math.isfinite(source_tp):
        raise ValueError("invalid source peak")
    if report.count("Headroom preflight complete: cases=3 conditions=4 diagnostic_only=1") != 1:
        raise ValueError("missing terminal preflight witness")
    if "V2 AB arm=" in report or "Known solution oracle:" in report:
        raise ValueError("preflight executed search or oracle")
    evidence = {}
    for raw in rows(report, "Headroom preflight: "):
        name, h, stage = raw["case"], float(raw["attenuation"]), raw["stage"]
        key = name, h, stage
        if key in evidence or name not in CASES or h not in HEADROOM:
            raise ValueError("unexpected preflight row")
        if stage not in ("before_recovery", "full_recovery", "bounded_recovery"):
            raise ValueError("unknown render stage")
        if raw["rendered"] not in ("0", "1") or raw["legal_pcm"] not in ("0", "1"):
            raise ValueError("invalid render flags")
        recovery = float(raw["recovery"])
        peak, tp = float(raw["sample_peak"]), float(raw["true_peak_db"])
        legal, rendered = raw["legal_pcm"] == "1", raw["rendered"] == "1"
        if not (0 <= recovery <= h) or legal and not rendered:
            raise ValueError("inconsistent render status")
        if legal and not (math.isfinite(peak) and 0 <= peak <= 1):
            raise ValueError("invalid legal PCM peak")
        if math.isfinite(tp) and not legal:
            raise ValueError("TP from illegal PCM")
        evidence[key] = dict(recovery=recovery, rendered=rendered, legal_pcm=legal,
                             sample_peak=peak if math.isfinite(peak) else None,
                             true_peak_db=tp if math.isfinite(tp) else None)
    records = []
    for name in CASES:
        for h in HEADROOM:
            before = evidence.pop((name,h,"before_recovery"))
            if before["recovery"] != 0:
                raise ValueError("prefix recovery must be zero")
            row = dict(case=name, attenuation=h, before=before)
            if h:
                full = evidence.pop((name,h,"full_recovery"))
                if full["recovery"] != h:
                    raise ValueError("incorrect full recovery")
                row["full"] = full
                tp = before["true_peak_db"]
                if tp is not None:
                    bounded = evidence.pop((name,h,"bounded_recovery"))
                    expected = min(h, max(0., -tp-.1))
                    if not math.isclose(bounded["recovery"],expected,rel_tol=0,abs_tol=1e-10):
                        raise ValueError("bounded recovery not derived from measured peak")
                    row["bounded"] = bounded
                else:
                    row["bounded"] = None
            records.append(row)
    if evidence:
        raise ValueError("unaccounted render rows")
    if not any(r["before"]["legal_pcm"] for r in records):
        raise ValueError("no valid native render at all")
    return dict(schema="rgsml.headroom-preflight/1", source=source,
                rows=records, compressor=rows(report,"Headroom compressor: "),
                graph_refusals=[line.split("Headroom preflight graph refused: ",1)[1]
                    for line in report.splitlines() if "Headroom preflight graph refused: " in line],
                authorizes_apply=False, blind_search_executed=False)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("exe", "source", "reports"):
        parser.add_argument("--"+key, type=Path, required=True)
    args = parser.parse_args()
    exe, source, reports = (p.resolve() for p in (args.exe,args.source,args.reports))
    reports.mkdir(parents=True,exist_ok=False)
    identity = sha256_file(source)
    env = env_for("generate",source,reports/"unused.wav","gain")
    env.pop("RGSML_L3_KNOWN_SOLUTION_OUTPUT")
    env["RGSML_L3_KNOWN_SOLUTION_GENERATE"] = "headroom-preflight"
    result = attest(run(exe,env,reports/"headroom-preflight.txt"))
    if sha256_file(source) != identity:
        raise ValueError("source changed")
    result.update(source_wav_sha256=identity, executable_sha256=sha256_file(exe))
    summary = json.dumps(result,indent=2,allow_nan=False)
    (reports/"manifest.json").write_text(summary,encoding="utf-8")
    print(summary)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
