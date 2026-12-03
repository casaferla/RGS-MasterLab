"""Compare historical quality recovery arms without promoting a graph."""
import argparse
import json
import math
from pathlib import Path
import re
from compare_l3_canonical_music import read_report, DOMAIN_NAMES, fingerprint
from l3_canonical_quality_report import proximity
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


TOPOLOGY_NAMES = ("merged-peq", "split-peq", "merged-peq-late-gain-p2", "split-peq-late-gain-p2")
WITNESS = re.compile(r"Canonical topology witness name=([\w-]+) measured=([01]) admissible=([01]) fresh=([01]) conforming=([01]) reason=([^\s]+)")
PEAK = re.compile(r"Canonical topology peak name=([\w-]+) linear=([^\s]+) ceiling=([^\s]+)")


SAFETY = re.compile(r"Canonical topology safety name=([\w-]+) peak_pass=([01]) peak_reason=(\d+) protected_pass=([01]) stereo_required=([01]) stereo_pass=([01]) stereo_reason=(-?\d+) stereo_cutoff=(-?\d+)")


def topology_safety(report, measured_names):
    records = SAFETY.findall(report)
    if len(records) != len(measured_names) or {r[0] for r in records} != measured_names:
        raise ValueError("missing, duplicate or unknown topology safety record")
    result = {}
    for name, peak, peak_reason, protected, required, stereo, stereo_reason, cutoff in records:
        peak, protected, required, stereo = (x == "1" for x in (peak, protected, required, stereo))
        peak_reason, stereo_reason, cutoff = map(int, (peak_reason, stereo_reason, cutoff))
        if (peak_reason not in range(4) or peak != (peak_reason == 0) or
                stereo_reason not in range(-1, 8) or cutoff not in range(-1, 3) or
                stereo != (not required or stereo_reason == 0) or
                (stereo_reason == -1 and cutoff != -1)):
            raise ValueError("inconsistent topology safety record")
        result[name] = dict(peak_pass=peak, peak_reason=peak_reason, protected_pass=protected,
                            stereo_required=required, stereo_pass=stereo, stereo_reason=stereo_reason,
                            stereo_cutoff=None if cutoff == -1 else cutoff)
    return result


def topology_witnesses(report, fixed_digest):
    """Report each diagnostic graph without imputing missing scores or qualifying Apply."""
    if fingerprint(report, "fixed") != fixed_digest:
        raise ValueError("topology experiment Fixed identity differs from baseline")
    matches = WITNESS.findall(report)
    if len(matches) != len(TOPOLOGY_NAMES) or {row[0] for row in matches} != set(TOPOLOGY_NAMES):
        raise ValueError("missing, duplicate or unknown topology witness")
    peaks = PEAK.findall(report)
    if len(peaks) != len({row[0] for row in peaks}):
        raise ValueError("duplicate topology peak")
    peak_map = {name: (finite(float(linear)), finite(float(ceiling))) for name, linear, ceiling in peaks}
    if set(peak_map) != {row[0] for row in matches if row[1] == "1"}:
        raise ValueError("topology peak ledger does not reconcile")

    safety_map = topology_safety(report, set(peak_map))

    def scores_for(role):
        result = proximity(report, role)
        scores = {name: result["domains"][name]["raw_pct"] for name in DOMAIN_NAMES}
        scores["Total"] = result["complete_total_pct"]
        return dict(proximity=result, **compare_scores(scores))

    rows = {}
    for name, measured, admissible, fresh, conforming, reason in matches:
        measured, admissible, fresh, conforming = (x == "1" for x in (measured, admissible, fresh, conforming))
        if (admissible and not measured or fresh and not admissible or conforming and not fresh
                or (reason == "none") != conforming):
            raise ValueError("inconsistent topology witness disposition")
        peak = ceiling = None
        if measured:
            peak, ceiling = peak_map[name]
            if peak < 0:
                if peak != -1:
                    raise ValueError("invalid missing peak sentinel")
                peak = None
            if ceiling != 0:
                raise ValueError("topology ceiling differs from historical experiment")
            if admissible and peak is None:
                raise ValueError("admissible topology lacks measured peak")
        gates = safety_map.get(name)
        if measured and admissible != all(gates[key] for key in ("peak_pass", "protected_pass", "stereo_pass")):
            raise ValueError("topology admission disagrees with independently measured gates")
        rows[name] = dict(measured=measured, admissible=admissible, fresh=fresh,
                          safety=gates,
                          conforming=conforming, reason=None if reason == "none" else reason,
                          measured_peak_linear=peak, ceiling_db_tp=ceiling,
                          measured_evidence=scores_for("topology-" + name + "-measured") if measured else None,
                          fresh_evidence=scores_for("topology-" + name + "-fresh") if conforming else None)
    return dict(schema="rgsml.ordinary-topology-witness/1", fixed_digest=fixed_digest,
                same_fixed_population=True, arms=rows,
                authorizes_product_apply=False, authorizes_default_change=False)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--baseline", type=Path, required=True)
    parser.add_argument("--legacy", type=Path)
    parser.add_argument("--directory", type=Path)
    parser.add_argument("--focused-topology", type=Path)
    parser.add_argument("--output", type=Path)
    parser.add_argument("--require-topology", action="store_true")
    args = parser.parse_args()
    base = load(args.baseline)
    provenance = base["provenance"]
    if args.focused_topology:
        if (not args.output or args.legacy or args.directory or args.require_topology or
                provenance.get("profile") != "ordinary-topology" or provenance.get("wav_sha256") != EXPECTED):
            parser.error("focused topology requires only the current ordinary-topology baseline, report and output")
        control = diagnostic(base, provenance, "absent", 16, base["fixed_digest"])
        report = read_report(args.focused_topology)
        if not re.search(r"PASS\s+:.*::nativeMeasuredWinnerUsesRealQtM12AndM13\(44k1\)", report):
            raise ValueError("missing focused topology QtTest pass")
        result = topology_witnesses(report, base["fixed_digest"])
        result.update(provenance=provenance, ordinary_control=control, historical_ci=64,
                      historical_scores_pct=HISTORICAL,
                      interpretation="Historical scores are context, not a current M13 result; all new topology evidence is diagnostic.")
        args.output.write_text(json.dumps(result, indent=2, allow_nan=False) + "\n", encoding="utf-8")
        return 0
    if not args.legacy or not args.directory or args.output:
        parser.error("historical comparison requires legacy and directory")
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
    if args.require_topology:
        try:
            if "ordinary-48" not in result["arms"]:
                raise ValueError("ordinary-48 control unavailable")
            result["ordinary_topology_witness"] = topology_witnesses(
                read_report(args.directory / "ordinary-48.txt"), fixed)
        except (OSError, KeyError, TypeError, ValueError) as exc:
            result["errors"]["ordinary-topology-witness"] = str(exc)
    result["diagnostic_recovery_arms"] = [name for name, row in result["arms"].items()
                                         if row["same_fixed_population"] and row["all_historical_scores_recovered"]]
    result["interpretation"] = "Legacy actual and fresh canonical diagnostic are separate evidence classes. A changed Fixed population is not a controlled comparison. No candidate is not zero. No quality result authorizes Apply."
    (args.directory / "comparison.json").write_text(json.dumps(result, indent=2, allow_nan=False) + "\n", encoding="utf-8")
    return 1 if result["errors"] else 0


if __name__ == "__main__":
    raise SystemExit(main())
