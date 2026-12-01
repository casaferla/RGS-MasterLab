"""Isolate one bounded multi-DSP headroom scheduling hypothesis."""
import argparse
import json
import math
from pathlib import Path
from compare_l3_canonical_music import DOMAIN_NAMES, read_report
from compare_l3_canonical_gain_recovery import serial_mode
from compare_l3_canonical_headroom import expected_fractions
from l3_canonical_quality_report import bind_provenance, summary


def joint_fraction(row):
    return row["gain_fraction"] != 1 and any(
        row["family"][k] for k in ("tonal", "spectral", "comp", "transient", "side", "stereo"))


def menu(rows):
    return [(row["family"], row["gain_fraction"]) for row in rows]


def compare(baseline, experiment, provenance):
    if provenance.get("profile") != "canonical-live-quality":
        raise ValueError("wrong joint headroom profile")
    a, b = (bind_provenance(summary(report), provenance, "experiment")
            for report in (baseline, experiment))
    if (a["joint_headroom_gain_hypothesis"] is not False or
            b["joint_headroom_gain_hypothesis"] is not True or
            a["fixed_headroom_gain_hypotheses"] is not True or
            b["fixed_headroom_gain_hypotheses"] is not True):
        raise ValueError("wrong joint headroom policies")
    keys = ("sample_rate_hz", "slots", "p2", "amounts", "independent_ceiling_db_tp",
            "fixed_digest", "fixed_target", "fixed_proximity", "caps", "gain_context",
            "bounded_input_gain_hypotheses", "standalone_role_coverage",
            "finer_second_pass", "gain_coupled_second_pass", "refine_active_input_gain")
    differences = [key for key in keys if a.get(key) != b.get(key)]
    if differences:
        raise ValueError("incomparable Fixed, policy or budget: " + ", ".join(differences))
    if a["status"] == b["status"] == "fixed-already-satisfies":
        return dict(status="inconclusive-fixed-already-satisfies", authorizes_product_apply=False)
    if a["caps"]["complement_cap"] != 0:
        raise ValueError("joint headroom isolation requires no complement round")
    for report in (baseline, experiment):
        serial_mode(report)
    original, changed = a["seed_families"], b["seed_families"]
    if any(joint_fraction(row) for row in original):
        raise ValueError("pure headroom baseline contains joint fraction")
    candidates = [i for i, row in enumerate(changed) if joint_fraction(row)]
    if len(candidates) > 1:
        raise ValueError("more than one joint insertion")
    if not candidates:
        if menu(original) != menu(changed):
            raise ValueError("seed menu changed without joint insertion")
        return dict(status="inconclusive-no-joint-proposal", authorizes_product_apply=False)
    i = candidates[0]
    row = changed[i]
    if menu(original) != menu(changed[:i] + changed[i+1:]):
        raise ValueError("joint insertion changed original seed menu")
    expected = expected_fractions(b["gain_context"], b["independent_ceiling_db_tp"])
    f = row["family"]
    if (not expected or not math.isclose(row["gain_fraction"], expected[0], rel_tol=1e-12, abs_tol=1e-12)
            or f["gain_destination"] != 0 or f["loudness"] != 1 or i == 0):
        raise ValueError("joint gain not derived from measured Fixed headroom")
    preceding = changed[i-1]
    if (preceding["gain_fraction"] != row["gain_fraction"] or joint_fraction(preceding)
            or preceding["family"]["loudness"] != 1 or preceding["family"]["gain_destination"] != 0):
        raise ValueError("joint hypothesis not adjacent to its pure gain hypothesis")
    if not any(item["family"] == f and item["gain_fraction"] == 1 for item in original):
        raise ValueError("joint hypothesis has no full-strength family in original menu")
    if original[:i] != changed[:i]:
        raise ValueError("pre-insertion seed evidence differs")
    measured = row.get("measured") is True
    result = dict(status="measured-comparison" if measured else "inconclusive-joint-not-measured",
                  authorizes_product_apply=False, joint_trial=row,
                  baseline_status=a["status"], experiment_status=b["status"],
                  baseline_attempts=a["attempts"], experiment_attempts=b["attempts"])
    if measured and a["status"] == b["status"] == "diagnostic-ready":
        p, q = a["fresh_proximity"], b["fresh_proximity"]
        result["raw_target_delta"] = b["fresh_target"]["raw"] - a["fresh_target"]["raw"]
        result["balanced_target_delta"] = b["diagnostic_cost"]["balanced"] - a["diagnostic_cost"]["balanced"]
        delta = {}
        for name in DOMAIN_NAMES:
            x, y = p["domains"][name], q["domains"][name]
            delta[name] = y["raw_pct"] - x["raw_pct"] if x["available"] and y["available"] else None
        x, y = p["complete_total_pct"], q["complete_total_pct"]
        delta["Total"] = y - x if x is not None and y is not None else None
        result["achieved_delta_pp"] = delta
        result["nonregressing_improvement"] = (all(v >= -1e-9 for v in delta.values()) and
            delta["Total"] > 1e-9) if all(v is not None for v in delta.values()) else None
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("baseline", "experiment", "provenance", "output"):
        parser.add_argument("--" + key, required=True)
    args = parser.parse_args()
    provenance = json.loads(Path(args.provenance).read_text(encoding="utf-8-sig"))
    result = compare(read_report(args.baseline), read_report(args.experiment), provenance)
    Path(args.output).write_text(json.dumps(result, indent=2, allow_nan=False) + "\n", encoding="utf-8")
    print(json.dumps(result, indent=2, allow_nan=False))
    if result["status"] != "measured-comparison":
        raise SystemExit(2)


if __name__ == "__main__":
    main()
