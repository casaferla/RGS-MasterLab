"""Summarize measured endpoint evidence without promoting a diagnostic trial.
Missing values remain null; independent maxima are never a joint result.
No new audio replay is required to summarize a manifest.
"""
import argparse
import json
import math
from pathlib import Path
import re
from statistics import median

DOMAINS = ("0", "1", "2", "3")
NAMES = ("Tonal", "Dynamics", "Stereo", "Loudness")


def rows(report, marker):
    return [dict(re.findall(r"([a-zA-Z0-9_]+)=([^\s]+)", line.split(marker, 1)[1]))
            for line in report.splitlines() if marker in line]


def finite(value):
    v = float(value)
    return v if math.isfinite(v) else None


def fixed_scores(report):
    result = {}
    for row in rows(report, "Canonical music proximity "):
        if row.get("role") != "fixed":
            continue
        key = row["domain"]
        if key not in DOMAINS or key in result:
            raise ValueError("ambiguous Fixed domain score")
        result[key] = finite(row["raw_pct"]) if row.get("available") == "1" else None
    return result


def observed_endpoint(report):
    records = rows(report, "Canonical music observed endpoint ")
    if not records:
        return None  # pre-envelope native report, not a zero result
    summaries = [r for r in records if "admissible" in r]
    domains = [r for r in records if "domain" in r]
    if len(summaries) != 1 or len(domains) != 4 or {r["domain"] for r in domains} != set(DOMAINS):
        raise ValueError("incomplete or duplicate observed endpoint")
    summary = summaries[0]
    admissible, complete = int(summary["admissible"]), int(summary["complete"])
    if not 0 <= complete <= admissible:
        raise ValueError("invalid observed endpoint counts")
    independent = {r["domain"]: finite(r["independent_max_pct"]) for r in domains}
    joint = {r["domain"]: finite(r["simultaneous_pct"]) for r in domains}
    minimum = finite(summary["simultaneous_min_pct"])
    if complete:
        if (minimum is None or any(v is None for v in joint.values())
                or not math.isclose(minimum, min(joint.values()), abs_tol=1e-10)
                or any(independent[k] is None or independent[k] < joint[k] for k in DOMAINS)):
            raise ValueError("observed simultaneous endpoint does not reconcile")
    elif minimum is not None or any(v is not None for v in joint.values()):
        raise ValueError("simultaneous endpoint without a complete trial")
    if not admissible and any(v is not None for v in independent.values()):
        raise ValueError("independent maximum without admissible trial")
    return dict(admissible=admissible, complete=complete, independent_max_pct=independent,
                simultaneous_min_pct=minimum, simultaneous_scores_pct=joint)


def phase_timing(report):
    times = rows(report, "Canonical music phase timing ")
    if not times:
        return None
    if len(times) != 1:
        raise ValueError("ambiguous native phase timing")
    result = {}
    for key in ("seed_wall_us", "seed_lane_work_us", "idir_wall_us"):
        value = int(times[0][key])
        if value < -1:
            raise ValueError("invalid phase duration")
        result[key] = value if value >= 0 else None
    return result


def summarize(manifest):
    if manifest.get("schema") != "rgsml.public-corpus/1" or not manifest.get("diagnostic_only"):
        raise ValueError("unsupported diagnostic corpus manifest")
    requested = manifest.get("requested_domain")
    if requested is not None and (type(requested) is not int or requested not in range(4)):
        raise ValueError("invalid requested domain")
    cases, scores, joint_mins = [], {k: [] for k in (*DOMAINS, "total")}, []
    isolated_scores = []
    global_deltas = {k: [] for k in (*DOMAINS, "total")}
    statuses = {}
    seen = set()
    for c in manifest["cases"]:
        key = c["id"]
        if key in seen:
            raise ValueError("duplicate corpus case")
        seen.add(key)
        outcome = c.get("outcome", "unclassified_failure")
        statuses[outcome] = statuses.get(outcome, 0) + 1
        blocked = c.get("blocked_objective")
        if outcome == "objective_unavailable":
            if (not isinstance(blocked, dict) or blocked.get("quality_qualified") is not False
                    or c.get("candidate_ready") is not False or c.get("scores")
                    or c.get("attempt_accounting") != {"calls": 0, "fresh": 0}):
                raise ValueError("unavailable objective cannot be a qualified score")
        elif blocked is not None:
            raise ValueError("unexpected blocked objective witness")
        qualified = c.get("harness_pass") is True and c.get("candidate_ready") is True and outcome == "qualified_diagnostic_candidate"
        isolated = c.get("scores", {}).get("fresh", {}) if qualified else {}
        fresh = (c.get("fresh_global_scores") or {}) if qualified and requested is not None else isolated
        fixed = (c.get("fixed_global_scores") or {}) if requested is not None else c.get("fixed_scores", {})
        delta = {}
        if requested is not None and qualified:
            if set(fresh) != set(scores) or set(fixed) != set(scores):
                raise ValueError("missing scoped global score witnesses")
            v = isolated.get(str(requested))
            if v is not None and math.isfinite(v):
                isolated_scores.append(v)
            for k in scores:
                before, after = fixed.get(k), fresh.get(k)
                if before is not None and after is not None and math.isfinite(before) and math.isfinite(after):
                    delta[k] = after - before
                    global_deltas[k].append(delta[k])
        for d in scores:
            v = fresh.get(d)
            if v is not None and math.isfinite(v):
                scores[d].append(v)
        complete = all(fresh.get(d) is not None and math.isfinite(fresh[d]) for d in DOMAINS)
        minimum = min(fresh[d] for d in DOMAINS) if complete else None
        if minimum is not None:
            joint_mins.append(minimum)
        cases.append(dict(id=key, source=c["source"], reference=c["reference"], category=c["category"],
                          outcome=outcome, harness_pass=c.get("harness_pass", False),
                          verified_fresh_pct=fresh, fixed_pct=fixed,
                          isolated_requested_fresh_pct=isolated.get(str(requested)) if requested is not None else None,
                          isolated_requested_fixed_pct=c.get("fixed_scores", {}).get(str(requested)) if requested is not None else None,
                          global_delta_pp=delta,
                          blocked_objective=blocked,
                          fresh_simultaneous_min_pct=minimum,
                          observed_endpoint=c.get("observed_endpoint"),
                          phase_timing=c.get("phase_timing"),
                          elapsed_seconds=c.get("elapsed_seconds")))
    def stats(values):
        return dict(n=len(values), minimum=min(values) if values else None,
                    median=median(values) if values else None, maximum=max(values) if values else None)
    return dict(schema="rgsml.public-corpus-endpoints/1", commit=manifest.get("commit"),
                executable_sha256=manifest.get("executable_sha256"), amount=manifest.get("amount"),
                policy=manifest.get("policy"), idir_mode=manifest.get("idir_mode"),
                requested_domain=requested,
                score_scope="global" if requested is not None else "original",
                isolated_requested_fresh_statistics_pct=stats(isolated_scores),
                global_delta_statistics_pp={name: stats(global_deltas[k])
                    for k, name in zip((*DOMAINS, "total"), (*NAMES, "Total"))},
                directional_cases=len(cases), unique_sources=len({n for c in cases for n in (c["source"], c["reference"])}),
                outcomes=statuses,
                objective_unavailable_count=statuses.get("objective_unavailable", 0),
                fresh_score_statistics_pct={name: stats(scores[k])
                    for k, name in zip((*DOMAINS, "total"), (*NAMES, "Total"))},
                fresh_simultaneous_min_statistics_pct=stats(joint_mins),
                fresh_all_four_above_50_count=sum(v > 50 for v in joint_mins),
                interpretation="Descriptive directional cases, not independent tracks or theoretical endpoint. "
                               "Fresh scores require diagnostic conformance; trial envelope is not Apply authority.",
                cases=cases)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("manifest", type=Path)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    result = summarize(json.loads(args.manifest.read_text(encoding="utf-8")))
    args.output.write_text(json.dumps(result, indent=2, allow_nan=False) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
