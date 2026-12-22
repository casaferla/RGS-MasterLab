"""Same-run, equal-budget gain hypothesis A/B; no Product Apply authority."""
import argparse
import json
from pathlib import Path
from compare_l3_canonical_music import entries, one, DOMAIN_NAMES, read_report
from l3_canonical_quality_report import bind_provenance, count, flag, summary


def serial_mode(report):
    mode = one([row for row in entries(report, "concurrency")
                if "requested_seed_lanes" in row], "recovery lane mode")
    outcome = one(entries(report, "concurrency outcome"), "recovery concurrency outcome")
    if (count(mode, "requested_seed_lanes") != 1 or count(mode, "dependent_idir_lanes") != 1
            or flag(outcome, "parallel_requested") or count(outcome, "companion_completed")
            or count(outcome, "serial_fallbacks")):
        raise ValueError("gain recovery A/B requires serial arms")


def compare(baseline, recovery, provenance):
    if provenance.get("profile") not in ("canonical-recovery", "canonical-quality-suite"):
        raise ValueError("wrong gain recovery experiment profile")
    a, b = (bind_provenance(summary(report), provenance) for report in (baseline, recovery))
    if a["bounded_input_gain_hypotheses"] is not False or b["bounded_input_gain_hypotheses"] is not True:
        raise ValueError("missing or inverted gain recovery policy")
    keys = ("sample_rate_hz", "slots", "p2", "amounts", "independent_ceiling_db_tp",
            "fixed_digest", "fixed_target", "fixed_proximity", "caps", "standalone_role_coverage",
            "finer_second_pass", "gain_coupled_second_pass", "refine_active_input_gain", "fixed_headroom_gain_hypotheses", "gain_context")
    differences = [key for key in keys if a.get(key) != b.get(key)]
    if differences:
        return dict(status="incomparable-fixed-or-budget", differences=differences,
                    authorizes_product_apply=False)
    if a["status"] == b["status"] == "fixed-already-satisfies":
        return dict(status="inconclusive-fixed-already-satisfies", authorizes_product_apply=False)
    for report in (baseline, recovery):
        serial_mode(report)
    if any(row["gain_fraction"] != 1 for row in a["seed_families"]):
        raise ValueError("baseline contains fractional gain")
    fractional = [row for row in b["seed_families"] if row["gain_fraction"] != 1]
    if any(row["gain_fraction"] not in (.5, .25) or row["family"]["loudness"] != 1
           or row["family"]["gain_destination"] != 0 for row in fractional):
        raise ValueError("unexpected recovery seed geometry")
    measured = [row for row in fractional if row.get("measured") is True]
    result = dict(status="measured-comparison" if measured else "inconclusive-no-fractional-trial",
                  authorizes_product_apply=False, baseline_status=a["status"],
                  recovery_status=b["status"], fractional_trials=fractional,
                  baseline_attempts=a["attempts"], recovery_attempts=b["attempts"],
                  baseline_timing_ms=a["timing_ms"], recovery_timing_ms=b["timing_ms"])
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
    for key in ("baseline", "recovery", "provenance", "output"):
        parser.add_argument("--" + key, required=True)
    args = parser.parse_args()
    provenance = json.loads(Path(args.provenance).read_text(encoding="utf-8-sig"))
    result = compare(read_report(args.baseline), read_report(args.recovery), provenance)
    Path(args.output).write_text(json.dumps(result, indent=2, allow_nan=False)+"\n", encoding="utf-8")
    print(json.dumps(result, indent=2, allow_nan=False))
    if result["status"] != "measured-comparison":
        raise SystemExit(2)


if __name__ == "__main__":
    main()
