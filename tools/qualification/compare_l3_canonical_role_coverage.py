"""Same-run equal-cap standalone DSP coverage experiment, diagnostic only."""
import argparse
import json
from pathlib import Path
from compare_l3_canonical_music import DOMAIN_NAMES, read_report
from compare_l3_canonical_gain_recovery import serial_mode
from l3_canonical_quality_report import bind_provenance, summary


def compare(baseline, coverage, provenance):
    if provenance.get("profile") not in ("canonical-coverage", "canonical-quality-suite"):
        raise ValueError("wrong coverage experiment profile")
    a, b = (bind_provenance(summary(report), provenance) for report in (baseline, coverage))
    if (a["standalone_role_coverage"] is not False or b["standalone_role_coverage"] is not True
            or a["bounded_input_gain_hypotheses"] is not False
            or b["bounded_input_gain_hypotheses"] is not False):
        raise ValueError("coverage A/B must vary only the standalone scheduling policy")
    keys = ("sample_rate_hz", "slots", "p2", "amounts", "independent_ceiling_db_tp",
            "fixed_digest", "fixed_target", "fixed_proximity", "caps",
            "finer_second_pass", "gain_coupled_second_pass", "refine_active_input_gain", "fixed_headroom_gain_hypotheses", "gain_context")
    differences = [key for key in keys if a.get(key) != b.get(key)]
    if differences:
        return dict(status="incomparable-fixed-or-budget", differences=differences,
                    authorizes_product_apply=False)
    if a["status"] == b["status"] == "fixed-already-satisfies":
        return dict(status="inconclusive-fixed-already-satisfies", authorizes_product_apply=False)
    for report in (baseline, coverage):
        serial_mode(report)
    old, new = a["seed_role_coverage"], b["seed_role_coverage"]
    gained = [role for role in new if new[role]["standalone_measured"] and not old[role]["standalone_measured"]]
    lost = [role for role in old if old[role]["standalone_measured"] and not new[role]["standalone_measured"]]
    measured = a["trials"]["seed"]["measured"] and b["trials"]["seed"]["measured"]
    result = dict(status="measured-comparison" if measured else "inconclusive-no-measured-arm",
                  authorizes_product_apply=False, baseline_status=a["status"], coverage_status=b["status"],
                  gained_standalone_roles=gained, lost_standalone_roles=lost,
                  baseline_role_coverage=old, experimental_role_coverage=new,
                  baseline_attempts=a["attempts"], coverage_attempts=b["attempts"],
                  baseline_timing_ms=a["timing_ms"], coverage_timing_ms=b["timing_ms"])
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
    for key in ("baseline", "coverage", "provenance", "output"):
        parser.add_argument("--" + key, required=True)
    args = parser.parse_args()
    provenance = json.loads(Path(args.provenance).read_text(encoding="utf-8-sig"))
    result = compare(read_report(args.baseline), read_report(args.coverage), provenance)
    Path(args.output).write_text(json.dumps(result, indent=2, allow_nan=False)+"\n", encoding="utf-8")
    print(json.dumps(result, indent=2, allow_nan=False))
    if result["status"] != "measured-comparison":
        raise SystemExit(2)


if __name__ == "__main__":
    main()
