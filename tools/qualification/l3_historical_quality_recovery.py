"""Compare historical quality recovery arms without promoting a graph."""
import argparse
import json
import math
from pathlib import Path
import re
from compare_l3_canonical_music import read_report, DOMAIN_NAMES
from l3_music_replay_provenance import EXPECTED

NAMES = (*DOMAIN_NAMES, "Total")
HISTORICAL = dict(zip(NAMES, (5.904843781, 5.713634546, 1.091631810, 55.081225438, 16.947833894)))
ARMS = {
    "terminal-drive-16": ("isolated-recovery", 16),
    "input-gain-terminal-16": ("isolated-recovery", 16),
    "ordinary-48": ("absent", 48),
}
AMOUNTS = dict(global_=0.80, tonal=0.90, dynamics=0.85, stereo=0.95, loudness=0.90)
AMOUNTS["global"] = AMOUNTS.pop("global_")


def load(path):
    return json.loads(Path(path).read_text(encoding="utf-8-sig"))


def finite(value):
    if value is None:
        return None
    if not isinstance(value, (int, float)) or not math.isfinite(value):
        raise ValueError("nonfinite or invalid score")
    return value


def compare_scores(scores):
    delta = {name: None if scores.get(name) is None else scores[name] - HISTORICAL[name] for name in NAMES}
    return dict(scores_pct=scores, delta_historical_pp=delta,
                all_historical_scores_recovered=all(v is not None and v >= -1e-6 for v in delta.values()))


def legacy_scores(report):
    if report.count("Full-track benchmark: M12 adoption and independent M13 numerical check passed") != 1:
        raise ValueError("legacy actual witness unavailable")
    values = re.findall(r"Achieved domain (\d+):\s*([-+0-9.eE]+)%", report)
    total = re.findall(r"Achieved total:\s*([-+0-9.eE]+)%", report)
    if len(values) != 4 or {int(k) for k, _ in values} != set(range(4)) or len(total) != 1:
        raise ValueError("ambiguous legacy scores")
    scores = {DOMAIN_NAMES[int(k)]: finite(float(v)) for k, v in values}
    scores["Total"] = finite(float(total[0]))
    return dict(evidence="actual-M13", **compare_scores(scores))


def diagnostic(record, provenance, expected_p2, cap, fixed_digest):
    if (record.get("schema") != "rgsml.canonical-music-quality/1" or
            record.get("authorizes_product_apply") is not False or record.get("provenance") != provenance):
        raise ValueError("inconsistent diagnostic provenance")
    if record.get("amounts") != AMOUNTS or record.get("sample_rate_hz") != 44100 or record.get("independent_ceiling_db_tp") != 0:
        raise ValueError("benchmark conditions changed")
    if record.get("p2") != expected_p2 or record.get("slots") != (7 if expected_p2 == "isolated-recovery" else 6):
        raise ValueError("unexpected recovery topology")
    if record.get("caps", {}).get("total_cap") != cap:
        raise ValueError("unexpected recovery budget")
    scores = {}
    if record["status"] == "diagnostic-ready":
        fresh = record["fresh_proximity"]
        scores = {name: finite(fresh["domains"][name]["raw_pct"]) for name in DOMAIN_NAMES}
        scores["Total"] = finite(fresh["complete_total_pct"])
    return dict(evidence="fresh-diagnostic", status=record["status"], p2=record["p2"], cap=cap,
                same_fixed_population=record.get("fixed_digest") == fixed_digest,
                attempts=record.get("attempts"), timing_ms=record.get("timing_ms"),
                safety_counts={phase: {key: counts.get(key) for key in ("attempted", "admissible", "peak_fail", "protected_fail", "stereo_fail")}
                               for phase, counts in record.get("trials", {}).items()},
                **compare_scores(scores))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--baseline", type=Path, required=True)
    parser.add_argument("--legacy", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    args = parser.parse_args()
    base = load(args.baseline)
    provenance = base["provenance"]
    if provenance.get("profile") != "historical-quality-recovery" or provenance.get("wav_sha256") != EXPECTED:
        raise ValueError("historical recovery provenance mismatch")
    result = dict(schema="rgsml.historical-quality-recovery/1", provenance=provenance,
                  historical_ci=64, historical_scores_pct=HISTORICAL,
                  legacy_control=legacy_scores(read_report(args.legacy)),
                  arms={}, errors={}, authorizes_product_apply=False, authorizes_default_change=False)
    fixed = base["fixed_digest"]
    result["arms"]["ordinary-16"] = diagnostic(base, provenance, "absent", 16, fixed)
    for name, (topology, cap) in ARMS.items():
        try:
            report = read_report(args.directory / (name + ".txt"))
            mode = {"terminal-drive-16": "drive", "input-gain-terminal-16": "input", "ordinary-48": "off"}[name]
            if re.findall(r"Canonical music recovery terminal=(\w+)", report) != [mode]:
                raise ValueError("terminal experiment mode does not match")
            if not re.search(r"PASS\s+:.*::nativeMeasuredWinnerUsesRealQtM12AndM13\(44k1\)", report):
                raise ValueError("missing QtTest pass")
            result["arms"][name] = diagnostic(load(args.directory / (name + ".json")), provenance, topology, cap, fixed)
        except (OSError, KeyError, TypeError, ValueError) as exc:
            result["errors"][name] = str(exc)
    result["diagnostic_recovery_arms"] = [name for name, row in result["arms"].items()
                                         if row["same_fixed_population"] and row["all_historical_scores_recovered"]]
    result["interpretation"] = "Legacy actual and fresh canonical diagnostic are separate evidence classes. A changed Fixed population is not a controlled comparison. No candidate is not zero. No quality result authorizes Apply."
    (args.directory / "comparison.json").write_text(json.dumps(result, indent=2, allow_nan=False) + "\n", encoding="utf-8")
    return 1 if result["errors"] else 0


if __name__ == "__main__":
    raise SystemExit(main())
