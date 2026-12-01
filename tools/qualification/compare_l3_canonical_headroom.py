"""Measured Fixed-headroom gain hypotheses, same-WAV equal-total-budget A/B."""
import argparse
import json
import math
from pathlib import Path
from compare_l3_canonical_music import DOMAIN_NAMES, read_report
from compare_l3_canonical_gain_recovery import serial_mode
from l3_canonical_quality_report import bind_provenance, summary


def expected_fractions(context, ceiling):
    if context is None:
        raise ValueError("missing Fixed gain context")
    peak, residual, prior = (context[k] for k in ("fixed_peak", "residual_db", "prior_gain_db"))
    if residual is None or residual <= 0:
        return []
    if peak is None or peak <= 0 or not -6 <= prior <= 6:
        raise ValueError("invalid measured peak or prior gain")
    correction = min(residual, ceiling-20*math.log10(peak)-.1, 6-prior)
    return [correction/residual, correction/residual*.5] if 0 < correction < residual else []


def compare(baseline, experiment, provenance):
    if provenance.get("profile") not in ("canonical-headroom", "canonical-headroom-complement", "canonical-quality-suite", "canonical-live-quality"):
        raise ValueError("wrong headroom profile")
    a = bind_provenance(summary(baseline), provenance, "baseline")
    b = bind_provenance(summary(experiment), provenance, "experiment")
    if (a["fixed_headroom_gain_hypotheses"] is not False or b["fixed_headroom_gain_hypotheses"] is not True
            or a["bounded_input_gain_hypotheses"] is not False or b["bounded_input_gain_hypotheses"] is not False
            or a["joint_headroom_gain_hypothesis"] or b["joint_headroom_gain_hypothesis"]):
        raise ValueError("incorrect headroom policies")
    keys = ("sample_rate_hz", "slots", "p2", "amounts", "independent_ceiling_db_tp",
            "fixed_digest", "fixed_target", "fixed_proximity", "caps", "gain_context",
            "standalone_role_coverage", "finer_second_pass", "gain_coupled_second_pass", "refine_active_input_gain")
    differences = [key for key in keys if a.get(key) != b.get(key)]
    if differences:
        return dict(status="incomparable-fixed-or-budget", differences=differences, authorizes_product_apply=False)
    if a["status"] == b["status"] == "fixed-already-satisfies":
        return dict(status="inconclusive-fixed-already-satisfies", authorizes_product_apply=False)
    if not a.get("caps") or a["caps"]["complement_cap"] != 0:
        raise ValueError("headroom comparison requires isolated seed policy")
    for report in (baseline, experiment):
        serial_mode(report)
    expected = expected_fractions(b["gain_context"], b["independent_ceiling_db_tp"])
    if any(row["gain_fraction"] != 1 for row in a["seed_families"]):
        raise ValueError("baseline contains fractional gain")
    fractional = [row for row in b["seed_families"] if row["gain_fraction"] != 1]
    observed = [row["gain_fraction"] for row in fractional]
    if len(observed) > len(expected) or any(
        not any(math.isclose(x, y, rel_tol=1e-12, abs_tol=1e-12) for y in expected) for x in observed):
        raise ValueError("gain fractions disagree with measured Fixed headroom")
    if len(set(observed)) != len(observed):
        raise ValueError("duplicate fractional hypotheses")
    for row in fractional:
        family = row["family"]
        if (family["loudness"] != 1 or family["gain_destination"] != 0 or
                any(family[k] for k in ("tonal","spectral","comp","transient","side","stereo"))):
            raise ValueError("headroom trial is not pure ordinary Input Gain")
    measured = [row for row in fractional if row.get("measured") is True]
    result = dict(status="measured-comparison" if measured else "inconclusive-no-headroom-trial",
                  authorizes_product_apply=False, fixed_gain_context=b["gain_context"],
                  expected_fractions=expected, fractional_trials=fractional,
                  baseline_status=a["status"], experiment_status=b["status"],
                  baseline_attempts=a["attempts"], experiment_attempts=b["attempts"],
                  baseline_timing_ms=a["timing_ms"], experiment_timing_ms=b["timing_ms"])
    if measured and a["status"] == b["status"] == "diagnostic-ready":
        p, q = a["fresh_proximity"], b["fresh_proximity"]
        result["raw_target_delta"] = b["fresh_target"]["raw"]-a["fresh_target"]["raw"]
        result["balanced_target_delta"] = b["diagnostic_cost"]["balanced"]-a["diagnostic_cost"]["balanced"]
        result["achieved_delta_pp"] = {}
        for name in DOMAIN_NAMES:
            x,y = p["domains"][name],q["domains"][name]
            result["achieved_delta_pp"][name] = y["raw_pct"]-x["raw_pct"] if x["available"] and y["available"] else None
        x,y = p["complete_total_pct"],q["complete_total_pct"]
        result["achieved_delta_pp"]["Total"] = y-x if x is not None and y is not None else None
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("baseline","experiment","provenance","output"):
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
