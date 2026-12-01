"""Equal-cap tonal seed research comparison; never authorizes Product Apply."""
import argparse
import json
from pathlib import Path
from compare_l3_canonical_music import DOMAIN_NAMES, read_report
from compare_l3_canonical_gain_recovery import serial_mode
from compare_l3_canonical_seed_parity import graph_rows, validate_graph_evidence
from l3_canonical_quality_report import bind_provenance, summary


def compare(baseline, experiment, provenance):
    if provenance.get("profile") != "canonical-tonal-refit":
        raise ValueError("wrong tonal refit profile")
    a = bind_provenance(summary(baseline), provenance, "baseline")
    b = bind_provenance(summary(experiment), provenance, "experiment")
    if a["robust_tonal_refit"] is not False or b["robust_tonal_refit"] is not True:
        raise ValueError("wrong tonal refit arms")
    keys = ("sample_rate_hz", "slots", "p2", "amounts", "independent_ceiling_db_tp",
            "fixed_digest", "fixed_target", "fixed_proximity", "caps",
            "bounded_input_gain_hypotheses", "standalone_role_coverage",
            "finer_second_pass", "gain_coupled_second_pass", "refine_active_input_gain",
            "fixed_headroom_gain_hypotheses", "joint_headroom_gain_hypothesis",
            "reserve_second_pass", "gain_context")
    differences = [k for k in keys if a.get(k) != b.get(k)]
    if differences:
        return dict(status="incomparable-fixed-or-budget", differences=differences,
                    authorizes_product_apply=False)
    if a["status"] == b["status"] == "fixed-already-satisfies":
        return dict(status="inconclusive-fixed-already-satisfies", authorizes_product_apply=False)
    if a["caps"]["repair_cap"] or a["caps"]["complement_cap"]:
        raise ValueError("tonal isolation requires no repair or complement round")
    for report, value in ((baseline, a), (experiment, b)):
        serial_mode(report)
        validate_graph_evidence(report, value)
    def family_key(row):
        return (tuple(sorted(row["family"].items())), row["gain_fraction"])
    left = {family_key(row): row for row in a["seed_families"] if row["disposition"] == "ready"}
    right = {family_key(row): row for row in b["seed_families"] if row["disposition"] == "ready"}
    ga = dict(graph_rows(baseline, "seed graph", ("sha256",)))
    gb = dict(graph_rows(experiment, "seed graph", ("sha256",)))
    paired, changed = [], 0
    for key in left.keys() & right.keys():
        x, y = left[key], right[key]
        different = ga[x["index"]] != gb[y["index"]]
        if not x["family"]["tonal"]:
            fields = ("measured", "admissible", "balanced_target", "raw_target",
                      "peak_linear", "peak_pass", "protected_pass", "stereo_pass", "domains")
            if different or any(x.get(k) != y.get(k) for k in fields):
                return dict(status="incomparable-non-tonal-control", authorizes_product_apply=False)
        elif different and x["measured"] and y["measured"]:
            changed += 1
            delta = {}
            for name in DOMAIN_NAMES:
                u = x.get("domains", {}).get(name, {}).get("raw_pct")
                v = y.get("domains", {}).get(name, {}).get("raw_pct")
                delta[name] = v-u if u is not None and v is not None else None
            paired.append(dict(family=x["family"], gain_fraction=x["gain_fraction"],
                               baseline_admitted=x["admissible"], experiment_admitted=y["admissible"],
                               achieved_delta_pp=delta))
    paired.sort(key=lambda row: (tuple(sorted(row["family"].items())), row["gain_fraction"]))
    result = dict(status="measured-comparison" if changed else "inconclusive-no-measured-refitted-seed",
                  authorizes_product_apply=False, paired_tonal_trials=paired,
                  refit_audit=b["tonal_refit_audit"], baseline_status=a["status"],
                  experiment_status=b["status"], baseline_attempts=a["attempts"],
                  experiment_attempts=b["attempts"], baseline_timing_ms=a["timing_ms"],
                  experiment_timing_ms=b["timing_ms"])
    if changed and not any(row["changed"] for row in b["tonal_refit_audit"]):
        raise ValueError("changed tonal graphs without refit evidence")
    if a["status"] == b["status"] == "diagnostic-ready":
        p, q = a["fresh_proximity"], b["fresh_proximity"]
        delta = {}
        for name in DOMAIN_NAMES:
            x, y = p["domains"][name], q["domains"][name]
            delta[name] = y["raw_pct"]-x["raw_pct"] if x["available"] and y["available"] else None
        x, y = p["complete_total_pct"], q["complete_total_pct"]
        delta["Total"] = y-x if x is not None and y is not None else None
        result["fresh_achieved_delta_pp"] = delta
        result["baseline_fresh"] = p
        result["experiment_fresh"] = q
        result["raw_target_delta"] = b["fresh_target"]["raw"]-a["fresh_target"]["raw"]
        result["balanced_target_delta"] = b["diagnostic_cost"]["balanced"]-a["diagnostic_cost"]["balanced"]
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("baseline", "experiment", "provenance", "output"):
        parser.add_argument("--"+key, required=True)
    args = parser.parse_args()
    provenance = json.loads(Path(args.provenance).read_text(encoding="utf-8-sig"))
    result = compare(read_report(args.baseline), read_report(args.experiment), provenance)
    Path(args.output).write_text(json.dumps(result, indent=2, allow_nan=False)+"\n", encoding="utf-8")
    print(json.dumps(result, indent=2, allow_nan=False))
    if result["status"] != "measured-comparison":
        raise SystemExit(2)


if __name__ == "__main__":
    main()
