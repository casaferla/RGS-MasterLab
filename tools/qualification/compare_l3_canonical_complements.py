"""Same-WAV equal-total-budget complement A/B, diagnostic only."""
import argparse
import json
from pathlib import Path
from compare_l3_canonical_music import DOMAIN_NAMES, read_report
from compare_l3_canonical_gain_recovery import serial_mode
from compare_l3_canonical_seed_parity import graph_rows, normalized_rows, validate_graph_evidence
from l3_canonical_quality_report import bind_provenance, summary


def compare(baseline, experiment, provenance, baseline_arm="baseline"):
    if provenance.get("profile") not in ("canonical-complement", "canonical-headroom-complement", "canonical-quality-suite", "canonical-live-quality"):
        raise ValueError("wrong complement experiment profile")
    a = bind_provenance(summary(baseline), provenance, baseline_arm)
    b = bind_provenance(summary(experiment), provenance, "experiment")
    keys = ("sample_rate_hz", "slots", "p2", "amounts", "independent_ceiling_db_tp",
            "fixed_digest", "fixed_target", "fixed_proximity", "bounded_input_gain_hypotheses",
            "standalone_role_coverage", "finer_second_pass", "gain_coupled_second_pass", "refine_active_input_gain", "fixed_headroom_gain_hypotheses", "joint_headroom_gain_hypothesis", "gain_context")
    differences = [key for key in keys if a.get(key) != b.get(key)]
    if differences:
        return dict(status="incomparable-fixed-or-budget", differences=differences, authorizes_product_apply=False)
    if a["status"] == b["status"] == "fixed-already-satisfies":
        return dict(status="inconclusive-fixed-already-satisfies", authorizes_product_apply=False)
    if not a.get("caps") or not b.get("caps"):
        return dict(status="incomparable-fixed-or-budget", differences=["caps"], authorizes_product_apply=False)
    if (a["caps"]["complement_cap"] != 0 or b["caps"]["complement_cap"] != 2
            or a["caps"]["repair_cap"] != 0 or b["caps"]["repair_cap"] != 0):
        raise ValueError("incorrect complement experiment arms")
    if any(a["caps"][key] != b["caps"][key] for key in ("seed_cap", "refinement_cap", "fresh_cap", "total_cap")):
        return dict(status="incomparable-fixed-or-budget", differences=["caps"], authorizes_product_apply=False)
    for report, value in ((baseline, a), (experiment, b)):
        serial_mode(report)
        validate_graph_evidence(report, value)
    if (a["seed_families"] != b["seed_families"] or
            graph_rows(baseline, "seed graph", ("sha256",)) != graph_rows(experiment, "seed graph", ("sha256",)) or
            normalized_rows(baseline, "seed trial") != normalized_rows(experiment, "seed trial")):
        return dict(status="incomparable-seed-screen", authorizes_product_apply=False)
    trials = b["complement_evidence"]
    measured = any(row["measured"] for row in trials)
    result = dict(status="measured-comparison" if measured else
                  ("inconclusive-no-measured-complement" if trials else "inconclusive-no-complement-proposed"),
                  authorizes_product_apply=False, baseline_status=a["status"], experiment_status=b["status"],
                  complement_trials=trials, baseline_attempts=a["attempts"], experiment_attempts=b["attempts"],
                  baseline_timing_ms=a["timing_ms"], experiment_timing_ms=b["timing_ms"])
    if measured and a["status"] == b["status"] == "diagnostic-ready":
        p, q = a["fresh_proximity"], b["fresh_proximity"]
        result["raw_target_delta"] = b["fresh_target"]["raw"] - a["fresh_target"]["raw"]
        result["balanced_target_delta"] = b["diagnostic_cost"]["balanced"] - a["diagnostic_cost"]["balanced"]
        result["achieved_delta_pp"] = {}
        for name in DOMAIN_NAMES:
            x, y = p["domains"][name], q["domains"][name]
            result["achieved_delta_pp"][name] = (
                y["raw_pct"] - x["raw_pct"] if x["available"] and y["available"] else None)
        x, y = p["complete_total_pct"], q["complete_total_pct"]
        result["achieved_delta_pp"]["Total"] = y - x if x is not None and y is not None else None
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("baseline", "experiment", "provenance", "output"):
        parser.add_argument("--" + key, required=True)
    args = parser.parse_args()
    provenance = json.loads(Path(args.provenance).read_text(encoding="utf-8-sig"))
    result = compare(read_report(args.baseline), read_report(args.experiment), provenance)
    Path(args.output).write_text(json.dumps(result, indent=2, allow_nan=False)+"\n", encoding="utf-8")
    print(json.dumps(result, indent=2, allow_nan=False))
    if result["status"] != "measured-comparison":
        raise SystemExit(2)


if __name__ == "__main__":
    main()
