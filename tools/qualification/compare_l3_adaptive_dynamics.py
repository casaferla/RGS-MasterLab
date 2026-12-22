"""Diagnostic A/B, not Product qualification or proof of generalization."""
import argparse
import json
from pathlib import Path
from compare_l3_canonical_music import read_report, DOMAIN_NAMES, entries
from compare_l3_canonical_seed_parity import validate_graph_evidence
from l3_canonical_quality_report import bind_provenance, summary, count, flag


def compare(control, adaptive, provenance):
    if provenance.get("profile") != "canonical-adaptive-dynamics":
        raise ValueError("wrong adaptive Dynamics profile")
    a = bind_provenance(summary(control), provenance, "baseline")
    b = bind_provenance(summary(adaptive), provenance, "experiment")
    if a["adaptive_dynamics"] is not False or b["adaptive_dynamics"] is not True:
        raise ValueError("incorrect adaptive Dynamics arms")
    keys = ("sample_rate_hz", "slots", "p2", "amounts", "independent_ceiling_db_tp",
            "fixed_digest", "fixed_target", "fixed_proximity", "caps",
            "corrective_domains", "robust_tonal_refit", "bounded_input_gain_hypotheses",
            "standalone_role_coverage", "finer_second_pass", "gain_coupled_second_pass",
            "refine_active_input_gain", "fixed_headroom_gain_hypotheses",
            "joint_headroom_gain_hypothesis", "reserve_second_pass", "gain_context")
    if any(a.get(k) != b.get(k) for k in keys):
        raise ValueError("incomparable native context or budget")
    if any(v != 1 for v in a["amounts"].values()) or a["p2"] != "absent":
        raise ValueError("adaptive comparison requires full Amount, no P2")
    for report, value in ((control, a), (adaptive, b)):
        validate_graph_evidence(report, value)
        lanes = [r for r in entries(report, "concurrency") if "requested_seed_lanes" in r]
        if len(lanes) != 1 or count(lanes[0], "requested_seed_lanes") != 1:
            raise ValueError("adaptive comparison requires serial seed lanes")
        if value["caps"]["total_cap"] != 16 or value["caps"]["seed_cap"] != 8:
            raise ValueError("unexpected adaptive budget")
        if any(value["caps"][k] for k in ("repair_cap", "complement_cap", "tonal_gain_cap")):
            raise ValueError("unrelated experimental round")
    def index_slots(report):
        result = {}
        for row in entries(report, "graph slot"):
            index, slot = count(row, "seed"), count(row, "slot")
            slots = result.setdefault(index, {})
            if slot in slots:
                raise ValueError("duplicate slot evidence")
            slots[slot] = (row["id"], flag(row, "bypass"), row["params_sha256"])
        return result
    def key(row):
        return tuple(sorted(row["family"].items())), row["gain_fraction"]
    def indexed(value):
        rows = [r for r in value["seed_families"] if r["disposition"] == "ready"]
        out = {key(r): r for r in rows}
        if len(out) != len(rows):
            raise ValueError("ambiguous repeated family")
        return out
    left, right = indexed(a), indexed(b)
    sa, sb = index_slots(control), index_slots(adaptive)
    ga = {count(r, "index"): r["sha256"] for r in entries(control, "seed graph")}
    gb = {count(r, "index"): r["sha256"] for r in entries(adaptive, "seed graph")}
    common = 0
    changed = 0
    for k in left.keys() & right.keys():
        x, y = left[k], right[k]
        slots_a, slots_b = sa.get(x["index"], {}), sb.get(y["index"], {})
        if set(slots_a) != set(range(6)) or set(slots_b) != set(range(6)):
            raise ValueError("incomplete matched slot evidence")
        for slot in range(6):
            if slots_a[slot][:2] != slots_b[slot][:2]:
                raise ValueError("adaptive change of ordinary identity or bypass")
            if slots_a[slot][2] != slots_b[slot][2] and not (
                    slot == 2 and x["family"]["spectral"] == 1 and b["adaptive_expansion_available"]):
                raise ValueError("unrelated DSP payload change")
        if (slots_a == slots_b) != (ga[x["index"]] == gb[y["index"]]):
            raise ValueError("typed slot and graph identity evidence disagree")
        if slots_a != slots_b:
            changed += 1
        if slots_a == slots_b:
            common += 1
            if any(x.get(k) != y.get(k) for k in ("measured", "admissible", "balanced_target",
                    "raw_target", "peak_linear", "peak_pass", "protected_pass", "stereo_pass", "domains")):
                raise ValueError("identical control graph measured differently")
    p, q = a.get("fresh_proximity"), b.get("fresh_proximity")
    delta = {n: q["domains"][n]["raw_pct"]-p["domains"][n]["raw_pct"]
             if p and q and p["domains"][n]["available"] and q["domains"][n]["available"] else None
             for n in DOMAIN_NAMES}
    pair_trials = [r for r in b["seed_families"] if r["disposition"] == "ready"
                   and r["family"]["spectral"] == 1 and r["family"]["transient"]
                   and not r["family"]["comp"]]
    return dict(status="measured-comparison" if b["adaptive_expansion_available"] and any(r["measured"] for r in pair_trials)
                else "inconclusive-no-adaptive-pair",
                authorizes_product_apply=False, unchanged_control_graphs=common, changed_matched_dynamics_graphs=changed,
                removed_family_count=len(left.keys()-right.keys()), added_family_count=len(right.keys()-left.keys()),
                adaptive_pair_trials=pair_trials, achieved_delta_pp=delta,
                control_status=a["status"], adaptive_status=b["status"],
                control_attempts=a["attempts"], adaptive_attempts=b["attempts"],
                control_fresh=p, adaptive_fresh=q,
                control_selection=a.get("same_pool_policy_comparison"),
                adaptive_selection=b.get("same_pool_policy_comparison"))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("control", "adaptive", "provenance", "output"):
        parser.add_argument("--"+key, required=True)
    args = parser.parse_args()
    manifest = json.loads(Path(args.provenance).read_text(encoding="utf-8-sig"))
    result = compare(read_report(args.control), read_report(args.adaptive), manifest)
    Path(args.output).write_text(json.dumps(result, indent=2, allow_nan=False)+"\n", encoding="utf-8")
    print(json.dumps(result, indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
