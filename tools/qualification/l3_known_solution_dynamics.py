"""Mission E: isolated Dynamics family witnesses, not a solver A/B."""
import argparse
import json
import os
from pathlib import Path
import tempfile
from l3_known_solution_pilot import (
    env_for, run, attest_generation, matched_pcm, frozen_distances,
    distance_recovery, attest_blocked_objective,
)
from l3_music_replay_provenance import sha256_file
from l3_public_music_v2 import rows, one, sha, scores
from l3_independent_stereo_report import reconcile

ROLES = {"dynamic-eq": ("E-deq-native", "E-deq-threshold"),
         "compressor": ("E-compressor",),
         "transient": ("E-transient", "E-crest")}


def attest(report, generation, case):
    fixed = matched_pcm(report, generation)
    if "V2 AB arm=" in report or "V2 AB budget " in report:
        raise ValueError("unexpected solver search")
    if "Known solution blocked complete:" in report:
        return dict(fixed=fixed, terminal="objective_unavailable",
                    blocked=attest_blocked_objective(report), alternatives=[])
    if report.count("Mission E complete: unchanged Fixed, no search") != 1:
        raise ValueError("missing isolation witness")
    gen = one(report, "Mission E generation: ")
    if gen.get("family") != case:
        raise ValueError("wrong family")
    results = rows(report, "Mission E result: ")
    count = int(one(report, "Mission E proposals: ")["count"])
    roles = [r["role"] for r in results]
    if len(roles) != count or len(set(roles)) != count or not all(r in ROLES[case] for r in roles):
        raise ValueError("missing, duplicate or wrong-family alternatives")
    if count > (2 if case == "dynamic-eq" else 1):
        raise ValueError("proposal cap exceeded")
    if case == "dynamic-eq" and count and roles[0] != "E-deq-native":
        raise ValueError("missing threshold control")
    alternatives = []
    baseline = frozen_distances(report, "AB-fixed")
    for row in results:
        role, terminal = row["role"], row["terminal"]
        result = dict(role=role, terminal=terminal)
        if terminal == "unavailable":
            if sum(f"Mission E refusal: role={role} " in line for line in report.splitlines()) != 1:
                raise ValueError("missing refusal")
        elif terminal in ("admissible", "rejected"):
            flags = ("peak_pass", "protected_pass", "stereo_pass")
            if not sha(row.get("pcm")) or any(row.get(k) not in ("0", "1") for k in flags):
                raise ValueError("missing native evidence")
            if (terminal == "admissible") != all(row[k] == "1" for k in flags):
                raise ValueError("inconsistent native admission")
            def select(marker):
                return [x for x in rows(report, marker) if x.get("phase") == role and x.get("index") == "0"]
            headers = select("Canonical music stereo safety ")
            if len(headers) != 1:
                raise ValueError("missing Stereo evidence")
            raw = reconcile(headers[0], select("Canonical music stereo broadband "),
                            select("Canonical music stereo cutoff "))
            if raw is not None and (raw["reason"] == 0) != (row["stereo_pass"] == "1"):
                raise ValueError("independent stereo verdict mismatch")
            distances = frozen_distances(report, role)
            result.update(pcm=row["pcm"], guards={k: row[k] == "1" for k in flags},
                          stereo=raw, scores=scores(report, role), distances=distances,
                          metric=distance_recovery(baseline, distances))
        else:
            raise ValueError("invalid native terminal")
        alternatives.append(result)
    return dict(fixed=fixed, terminal="measured_or_classified" if count else "no_family_proposal",
                generation_audit=gen, fixed_distances=baseline, alternatives=alternatives)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", required=True, type=Path)
    parser.add_argument("--source", required=True, action="append", type=Path)
    parser.add_argument("--reports", required=True, type=Path)
    args = parser.parse_args()
    exe, reports = args.exe.resolve(), args.reports.resolve()
    reports.mkdir(parents=True, exist_ok=False)
    sources = {p.stem: p.resolve() for p in args.source}
    if set(sources) != {"origami", "eyes"}:
        raise ValueError("fixed two-source design")
    plan = (("origami", "dynamic-eq"), ("eyes", "dynamic-eq"),
            ("origami", "compressor"), ("origami", "transient"))
    output = dict(schema="rgsml.mission-e-dynamics/1", commit=os.environ.get("GITHUB_SHA"),
                  executable_sha256=sha256_file(exe), cases=[], authorizes_apply=False)
    with tempfile.TemporaryDirectory(prefix="rgsml-mission-e-") as work:
        for i, (name, case) in enumerate(plan):
            original = sources[name]
            target = Path(work) / f"{i}.wav"
            src_hash = sha256_file(original)
            generation = attest_generation(run(exe, env_for("generate", original, target, case),
                                               reports / f"{name}-{case}-generation.txt"), case)
            ref_hash = sha256_file(target)
            env = env_for("oracle", original, target, case)
            env["RGSML_L3_KNOWN_SOLUTION_DYNAMICS"] = "1"
            evidence = attest(run(exe, env, reports / f"{name}-{case}.txt"), generation, case)
            if sha256_file(original) != src_hash or sha256_file(target) != ref_hash:
                raise ValueError("source changed")
            output["cases"].append(dict(source_name=name, case=case, source_sha256=src_hash,
                                        reference_sha256=ref_hash, generation=generation, **evidence))
            (reports / "manifest.json").write_text(json.dumps(output, indent=2, allow_nan=False),
                                                    encoding="utf-8")
    print(json.dumps(output, indent=2, allow_nan=False))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
