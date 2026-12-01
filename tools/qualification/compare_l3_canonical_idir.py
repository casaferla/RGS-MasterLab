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
    peak = mode == "peak-repair-coupled"
    combined = mode == "headroom-complement-coupled" or peak
    reserved = mode == "coupled-reserved"
    if combined:
        if provenance.get("profile") != ("canonical-peak-repair-idir" if peak else "canonical-headroom-idir"):
            raise ValueError("wrong combined IDIR experiment profile")
    elif reserved:
        if provenance.get("profile") not in ("canonical-idir-reserved", "canonical-live-quality"):
            raise ValueError("wrong reserved IDIR experiment profile")
    elif provenance.get("profile") not in ("canonical-idir", "canonical-quality-suite", "canonical-live-quality", "canonical-idir-reserved") or mode not in ("fine", "coupled"):
        raise ValueError("wrong IDIR experiment profile")
    a = bind_provenance(summary(baseline), provenance, "experiment" if reserved or combined else "baseline")
    b = bind_provenance(summary(experiment), provenance, "experiment")
    if tuple(a[k] for k in POLICIES) != EXPECTED["coupled" if reserved else "standard"] or tuple(b[k] for k in POLICIES) != EXPECTED["coupled" if reserved or combined else mode]:
        raise ValueError("wrong IDIR policy arms")
    if (reserved and (a["reserve_second_pass"] is not False or b["reserve_second_pass"] is not True)
            or combined and (a["reserve_second_pass"] is not False or b["reserve_second_pass"] is not True)
            or not reserved and not combined and (a["reserve_second_pass"] or b["reserve_second_pass"])):
        raise ValueError("wrong second-pass reservation policy")
    keys = ("sample_rate_hz", "slots", "p2", "amounts", "independent_ceiling_db_tp",
            "fixed_digest", "fixed_target", "fixed_proximity", "bounded_input_gain_hypotheses",
            "standalone_role_coverage", "caps", "fixed_headroom_gain_hypotheses", "joint_headroom_gain_hypothesis", "gain_context")
    differences = [key for key in keys if a.get(key) != b.get(key)]
    if differences:
        return dict(status="incomparable-fixed-or-budget", differences=differences, authorizes_product_apply=False)
    if a["status"] == b["status"] == "fixed-already-satisfies":
        return dict(status="inconclusive-fixed-already-satisfies", authorizes_product_apply=False)
    if not a.get("caps") or a["caps"]["repair_cap"] != (2 if peak else 0) or a["caps"]["complement_cap"] != (2 if combined and not peak else 0):
        raise ValueError("wrong IDIR isolation budget")
    if combined and not peak and (not a["fixed_headroom_gain_hypotheses"] or a["joint_headroom_gain_hypothesis"]):
        raise ValueError("combined IDIR must use Fixed headroom and the same complement policy")
    for report, value in ((baseline, a), (experiment, b)):
        serial_mode(report)
        validate_graph_evidence(report, value)
    if (a["seed_families"] != b["seed_families"] or
            graph_rows(baseline, "seed graph", ("sha256",)) != graph_rows(experiment, "seed graph", ("sha256",)) or
            normalized_rows(baseline, "seed trial") != normalized_rows(experiment, "seed trial")):
        return dict(status="incomparable-seed-screen", authorizes_product_apply=False)
    if combined:
        if a["idir_start"] != b["idir_start"]:
            return dict(status="incomparable-refinement-start", authorizes_product_apply=False)
        if (a["attempts"]["idir_trials"] or b["attempts"]["idir_trials"]) and a["idir_start"] is None:
            raise ValueError("combined comparison lacks observed refinement center")
        if (a["complement_evidence"] != b["complement_evidence"] or
                graph_rows(baseline, "complement graph", ("sha256",)) != graph_rows(experiment, "complement graph", ("sha256",)) or
                normalized_rows(baseline, "complement trial") != normalized_rows(experiment, "complement trial")):
            return dict(status="incomparable-complement-round", authorizes_product_apply=False)
        if peak and (a["repair_evidence"] != b["repair_evidence"] or
                graph_rows(baseline, "repair graph", ("sha256",)) != graph_rows(experiment, "repair graph", ("sha256",)) or
                normalized_rows(baseline, "repair trial") != normalized_rows(experiment, "repair trial")):
            return dict(status="incomparable-repair-round", authorizes_product_apply=False)
        for kind in ("observation", "trial domain"):
            left = [r for r in normalized_rows(baseline, kind) if r["phase"] in ("seed", "complement", "repair")]
            right = [r for r in normalized_rows(experiment, kind) if r["phase"] in ("seed", "complement", "repair")]
            if left != right:
                return dict(status="incomparable-pre-refinement-measurement", authorizes_product_apply=False)
    measured = b["trials"]["idir"]["measured"]
    joint = b["trials"]["idir"]["gain_coupled_measured"]
    changed = (graph_rows(baseline, "IDIR graph", ("center", "trial")) !=
               graph_rows(experiment, "IDIR graph", ("center", "trial")))
    status = ("inconclusive-no-measured-idir" if not measured else
              "inconclusive-no-coupled-trial" if mode in ("coupled", "coupled-reserved", "headroom-complement-coupled", "peak-repair-coupled") and not joint else
              "inconclusive-no-changed-probes" if not changed else "measured-comparison")
    result = dict(status=status, mode=mode, authorizes_product_apply=False,
                  baseline_status=a["status"], experiment_status=b["status"],
                  baseline_attempts=a["attempts"], experiment_attempts=b["attempts"],
                  baseline_idir=a["trials"]["idir"], experiment_idir=b["trials"]["idir"],
                  baseline_pass_attempts=a["idir_pass_attempts"], experiment_pass_attempts=b["idir_pass_attempts"],
                  baseline_timing_ms=a["timing_ms"], experiment_timing_ms=b["timing_ms"])
    result["baseline_start"] = a.get("idir_start")
    result["experiment_start"] = b.get("idir_start")
    result["baseline_eligibility"] = a.get("idir_eligibility")
    result["experiment_eligibility"] = b.get("idir_eligibility")
    if status == "inconclusive-no-coupled-trial" and b.get("idir_eligibility"):
        e = b["idir_eligibility"]
        stop = b.get("idir_stop") or {}
        start = b.get("idir_start")
        result["coupled_missing_reason"] = ("input-gain-bypassed-at-refinement-start" if start is not None and not start["input_gain_active"]
            else "input-gain-coordinate-unavailable" if not e["input_gain_eligible"]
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
    parser.add_argument("--mode", choices=("fine", "coupled", "coupled-reserved", "headroom-complement-coupled", "peak-repair-coupled"), required=True)
    args = parser.parse_args()
    provenance = json.loads(Path(args.provenance).read_text(encoding="utf-8-sig"))
    result = compare(read_report(args.baseline), read_report(args.experiment), provenance, args.mode)
    Path(args.output).write_text(json.dumps(result, indent=2, allow_nan=False)+"\n", encoding="utf-8")
    print(json.dumps(result, indent=2, allow_nan=False))
    if result["status"] != "measured-comparison":
        raise SystemExit(2)


if __name__ == "__main__":
    main()
