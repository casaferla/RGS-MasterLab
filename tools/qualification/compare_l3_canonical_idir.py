"""Equal-total-budget IDIR comparison; no Product Apply authority."""
import argparse
import json
from pathlib import Path
from compare_l3_canonical_music import DOMAIN_NAMES, read_report
from compare_l3_canonical_gain_recovery import serial_mode
from compare_l3_canonical_seed_parity import graph_rows, normalized_rows, validate_graph_evidence
from l3_canonical_quality_report import bind_provenance, summary

POLICIES = ("finer_second_pass", "gain_coupled_second_pass", "refine_active_input_gain")
EXPECTED = {"standard": (False, False, False), "fine": (True, False, False), "coupled": (True, True, True)}


def compare(baseline, experiment, provenance, mode):
    reserved = mode == "coupled-reserved"
    if reserved:
        if provenance.get("profile") not in ("canonical-idir-reserved", "canonical-live-quality"):
            raise ValueError("wrong reserved IDIR experiment profile")
    elif provenance.get("profile") not in ("canonical-idir", "canonical-quality-suite", "canonical-live-quality", "canonical-idir-reserved") or mode not in ("fine", "coupled"):
        raise ValueError("wrong IDIR experiment profile")
    a = bind_provenance(summary(baseline), provenance, "experiment" if reserved else "baseline")
    b = bind_provenance(summary(experiment), provenance, "experiment")
    if tuple(a[k] for k in POLICIES) != EXPECTED["coupled" if reserved else "standard"] or tuple(b[k] for k in POLICIES) != EXPECTED["coupled" if reserved else mode]:
        raise ValueError("wrong IDIR policy arms")
    if (reserved and (a["reserve_second_pass"] is not False or b["reserve_second_pass"] is not True)
            or not reserved and (a["reserve_second_pass"] or b["reserve_second_pass"])):
        raise ValueError("wrong second-pass reservation policy")
    keys = ("sample_rate_hz", "slots", "p2", "amounts", "independent_ceiling_db_tp",
            "fixed_digest", "fixed_target", "fixed_proximity", "bounded_input_gain_hypotheses",
            "standalone_role_coverage", "caps", "fixed_headroom_gain_hypotheses", "joint_headroom_gain_hypothesis", "gain_context")
    differences = [key for key in keys if a.get(key) != b.get(key)]
    if differences:
        return dict(status="incomparable-fixed-or-budget", differences=differences, authorizes_product_apply=False)
    if a["status"] == b["status"] == "fixed-already-satisfies":
        return dict(status="inconclusive-fixed-already-satisfies", authorizes_product_apply=False)
    if not a.get("caps") or a["caps"]["complement_cap"] != 0 or a["caps"]["repair_cap"] != 0:
        raise ValueError("IDIR isolation requires no complement or peak repair round")
    for report, value in ((baseline, a), (experiment, b)):
        serial_mode(report)
        validate_graph_evidence(report, value)
    if (a["seed_families"] != b["seed_families"] or
            graph_rows(baseline, "seed graph", ("sha256",)) != graph_rows(experiment, "seed graph", ("sha256",)) or
            normalized_rows(baseline, "seed trial") != normalized_rows(experiment, "seed trial")):
        return dict(status="incomparable-seed-screen", authorizes_product_apply=False)
    measured = b["trials"]["idir"]["measured"]
    joint = b["trials"]["idir"]["gain_coupled_measured"]
    changed = (graph_rows(baseline, "IDIR graph", ("center", "trial")) !=
               graph_rows(experiment, "IDIR graph", ("center", "trial")))
    status = ("inconclusive-no-measured-idir" if not measured else
              "inconclusive-no-coupled-trial" if mode in ("coupled", "coupled-reserved") and not joint else
              "inconclusive-no-changed-probes" if not changed else "measured-comparison")
    result = dict(status=status, mode=mode, authorizes_product_apply=False,
                  baseline_status=a["status"], experiment_status=b["status"],
                  baseline_attempts=a["attempts"], experiment_attempts=b["attempts"],
                  baseline_idir=a["trials"]["idir"], experiment_idir=b["trials"]["idir"],
                  baseline_pass_attempts=a["idir_pass_attempts"], experiment_pass_attempts=b["idir_pass_attempts"],
                  baseline_timing_ms=a["timing_ms"], experiment_timing_ms=b["timing_ms"])
    result["baseline_eligibility"] = a.get("idir_eligibility")
    result["experiment_eligibility"] = b.get("idir_eligibility")
    if status == "inconclusive-no-coupled-trial" and b.get("idir_eligibility"):
        e = b["idir_eligibility"]
        stop = b.get("idir_stop") or {}
        result["coupled_missing_reason"] = ("input-gain-coordinate-unavailable" if not e["input_gain_eligible"]
            else "no-eligible-non-gain-slot" if not e["slot_mask"] & 62
            else "second-sweep-not-reached" if stop.get("passes") == 1
            else "legal-coupled-block-exceeded-remaining-budget" if e["coupled_proposed"] and not e["coupled_dispatched"]
            else "no-legal-coupled-proposal" if not e["coupled_proposed"]
            else "no-measured-coupled-trial")
    if status == "measured-comparison" and a["status"] == b["status"] == "diagnostic-ready":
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
    parser.add_argument("--mode", choices=("fine", "coupled", "coupled-reserved"), required=True)
    args = parser.parse_args()
    provenance = json.loads(Path(args.provenance).read_text(encoding="utf-8-sig"))
    result = compare(read_report(args.baseline), read_report(args.experiment), provenance, args.mode)
    Path(args.output).write_text(json.dumps(result, indent=2, allow_nan=False)+"\n", encoding="utf-8")
    print(json.dumps(result, indent=2, allow_nan=False))
    if result["status"] != "measured-comparison":
        raise SystemExit(2)


if __name__ == "__main__":
    main()
