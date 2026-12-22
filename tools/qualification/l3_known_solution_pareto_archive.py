"""Mission F offline seed archive audit. Never reconstruct or authorize Apply.
One immutable Fixed, one arm, four comparable signed domain scores.
No new renders. Incomplete evidence is excluded, never imputed.
"""
import argparse
import json
import math
from pathlib import Path
import zipfile

from l3_public_music_v2 import rows, sha
from l3_known_solution_pilot import frozen_distances

ARMS = ("V1-16", "V2-16")
DOMAINS = tuple(range(4))


def frontier(pool):
    def dominates(a, b):
        return all(x >= y for x, y in zip(a["scores"], b["scores"])) and any(
            x > y for x, y in zip(a["scores"], b["scores"]))
    return [p for p in pool if not any(dominates(q, p) for q in pool)]


def bounded_archive(front, cap=8):
    if not 4 <= cap <= 10:
        raise ValueError("archive cap must accommodate all domain extremes")
    if len(front) <= cap:
        return front[:]
    chosen = []
    for d in DOMAINS:
        item = max(front, key=lambda p: (p["scores"][d], -p["index"]))
        if item not in chosen:
            chosen.append(item)
    spans = [max(p["scores"][d] for p in front) - min(p["scores"][d] for p in front)
             for d in DOMAINS]
    def distance(a, b):
        return sum(((a["scores"][d] - b["scores"][d]) / spans[d]) ** 2
                   for d in DOMAINS if spans[d] > 0)
    while len(chosen) < cap:
        remaining = [p for p in front if p not in chosen]
        chosen.append(max(remaining, key=lambda p: (min(distance(p, q) for q in chosen), -p["index"])))
    return chosen


def audit(report, arm, cap=8):
    fixed = frozen_distances(report, "AB-fixed")
    if fixed is None or any(not all(d[k] for k in ("requested", "current", "complete"))
                            or d["coverage"] is None or d["coverage"] < .60
                            or d["baseline"] is None for d in fixed):
        return dict(status="incomparable_fixed", candidates=[], archive=[])
    def indexed(marker, predicate=lambda r: True):
        selected = [r for r in rows(report, marker) if r.get("arm") == arm and predicate(r)]
        result = {int(r["index"]): r for r in selected}
        if len(result) != len(selected):
            raise ValueError("duplicate " + marker)
        return result
    graphs = indexed("V2 AB seed ")
    trials = indexed("V2 AB trial ", lambda r: "measured" in r and "admissible" in r)
    safety = indexed("V2 AB trial safety ")
    ledger = indexed("Known solution trial: ", lambda r: r["phase"] == "seed")
    values, distances, families = {}, {}, {}
    for r in rows(report, "V2 AB trial domain "):
        if r.get("arm") != arm:
            continue
        i, d = int(r["index"]), int(r["domain"])
        if d not in DOMAINS or d in values.setdefault(i, {}):
            raise ValueError("duplicate or invalid score domain")
        values[i][d] = float(r["raw_pct"])
    for r in rows(report, "Known solution trial distance: "):
        if r.get("arm") == arm and r["phase"] == "seed":
            distances.setdefault(int(r["index"]), []).append(r)
    for r in rows(report, "V2 AB trial family "):
        if r.get("arm") == arm:
            families.setdefault(int(r["index"]), []).append(r["family"])
    pool, excluded, seen = [], [], set()
    for i, t in sorted(trials.items()):
        if t["measured"] != "1" or t["admissible"] != "1":
            continue
        g, l, v = safety.get(i, {}), ledger.get(i, {}), values.get(i, {})
        flags = ("peak_pass", "protected_pass", "stereo_pass")
        if not (l.get("measured") == l.get("admitted") == l.get("observed") == "1"
                and all(g.get(k) == l.get(k) == "1" for k in flags)):
            excluded.append(dict(index=i, reason="missing_or_inconsistent_guard_evidence"))
            continue
        identity = graphs.get(i, {}).get("graph")
        if not sha(identity) or identity in seen:
            excluded.append(dict(index=i, reason="missing_or_duplicate_graph_identity"))
            continue
        raw = distances.get(i, [])
        synthetic = "\n".join("Known solution distance: role=trial " +
            " ".join(f"{k}={x}" for k, x in r.items() if k not in ("arm", "phase", "index")) for r in raw)
        distance = frozen_distances(synthetic, "trial")
        if (set(v) != set(DOMAINS) or not all(math.isfinite(x) for x in v.values())
                or distance is None or any(not all(d[k] for k in ("requested", "current", "complete"))
                or d["candidate"] is None or (d["coverage"], d["baseline"], d["p_close"]) !=
                    (f["coverage"], f["baseline"], f["p_close"]) for d, f in zip(distance, fixed))):
            excluded.append(dict(index=i, reason="incomparable_domain_population"))
            continue
        seen.add(identity)
        pool.append(dict(index=i, graph=identity, scores=[v[d] for d in DOMAINS],
                         families=sorted(set(families.get(i, [])))))
    front = frontier(pool)
    return dict(status="measured_seed_archive" if pool else "no_comparable_admitted_seed",
                candidates=pool, excluded=excluded, frontier=front,
                archive=bounded_archive(front, cap), authorizes_apply=False)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--artifact", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    output = dict(schema="rgsml.mission-f-seed-archive/1", authorizes_apply=False, cases=[])
    with zipfile.ZipFile(args.artifact) as z:
        for name in sorted(z.namelist()):
            if not name.endswith("-blind.txt"):
                continue
            report = z.read(name).decode("utf-8-sig", errors="replace")
            for arm in ARMS:
                output["cases"].append(dict(report=name, arm=arm, **audit(report, arm)))
    args.output.write_text(json.dumps(output, indent=2, allow_nan=False), encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
