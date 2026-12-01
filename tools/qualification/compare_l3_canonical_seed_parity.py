"""Same-run canonical seed serial/parallel qualification, not Product Apply.

Dependent IDIR and independent fresh verification remain serial in both arms.
The result is inconclusive unless a companion actually completed work.
"""
import argparse
import json
import re
from pathlib import Path
from compare_l3_canonical_music import entries, one, fingerprint, read_report
from l3_canonical_quality_report import summary, count, flag


def digest(value):
    if re.fullmatch(r"[a-fA-F0-9]{64}", value) is None:
        raise ValueError("invalid graph fingerprint")
    return value.lower()


def graph_rows(report, kind, expected_fields):
    result = []
    seen = set()
    for row in entries(report, kind):
        index = count(row, "index")
        if index in seen:
            raise ValueError(f"{kind}: duplicate graph index")
        seen.add(index)
        result.append((index, *(digest(row[field]) for field in expected_fields)))
    return result


def normalized_rows(report, kind):
    """Exclude only timing. Preserve full measured and rejected trial records."""
    return [{k: v for k, v in row.items() if k != "elapsed_us"} for row in entries(report, kind)]


def compare(serial, parallel):
    a, b = summary(serial), summary(parallel)
    left_mode = one(entries(serial, "concurrency"), "serial concurrency") if not entries(serial, "concurrency outcome") else [
        row for row in entries(serial, "concurrency") if "requested_seed_lanes" in row][0]
    right_mode = one([row for row in entries(parallel, "concurrency") if "requested_seed_lanes" in row], "parallel concurrency")
    if (count(left_mode, "requested_seed_lanes") != 1 or count(right_mode, "requested_seed_lanes") != 2 or
            count(left_mode, "dependent_idir_lanes") != 1 or count(right_mode, "dependent_idir_lanes") != 1):
        raise ValueError("incorrect parity arm lane mode")
    checks = ("sample_rate_hz", "slots", "p2", "amounts", "independent_ceiling_db_tp",
              "fixed_digest", "fixed_target", "fixed_proximity", "caps")
    mismatches = [k for k in checks if a.get(k) != b.get(k)]
    if mismatches:
        return {"status": "incomparable-fixed-or-policy", "mismatches": mismatches}
    if a["status"] == b["status"] == "fixed-already-satisfies":
        return {"status": "inconclusive-fixed-already-satisfies"}
    left = one(entries(serial, "concurrency outcome"), "serial outcome")
    right = one(entries(parallel, "concurrency outcome"), "parallel outcome")
    companions = count(right, "companion_completed")
    fallbacks = count(right, "serial_fallbacks")
    if flag(left, "parallel_requested") or count(left, "companion_completed") or count(left, "serial_fallbacks"):
        raise ValueError("serial arm reports concurrent execution")
    if not flag(right, "parallel_requested") or companions > b["attempts"]["seed_trials"] // 2:
        raise ValueError("parallel arm has impossible companion accounting")
    if not companions:
        return {"status": "inconclusive-no-companion", "serial_fallbacks": fallbacks}
    differences = [k for k in ("status", "attempts", "fresh_target", "fresh_proximity", "diagnostic_cost")
                   if a.get(k) != b.get(k)]
    for kind, fields in (("seed graph", ("sha256",)), ("IDIR graph", ("center", "trial"))):
        if graph_rows(serial, kind, fields) != graph_rows(parallel, kind, fields):
            differences.append(kind)
    for kind in ("seed trial", "IDIR trial", "observation", "trial domain", "IDIR summary",
                 "winner graph", "fresh conformance"):
        if normalized_rows(serial, kind) != normalized_rows(parallel, kind):
            differences.append(kind)
    for role in ("selected", "fresh"):
        left_digest = entries(serial, "fingerprint", role)
        right_digest = entries(parallel, "fingerprint", role)
        if bool(left_digest) != bool(right_digest) or (left_digest and
                fingerprint(serial, role) != fingerprint(parallel, role)):
            differences.append(f"{role} numerical population")
    if differences:
        return {"status": "mismatch", "differences": differences,
                "companion_completed": companions, "serial_fallbacks": fallbacks}
    return {"status": "qualified-parity" if a["status"] == "diagnostic-ready" else "matched-negative-outcome",
            "companion_completed": companions, "serial_fallbacks": fallbacks,
            "serial_timing_ms": a["timing_ms"], "parallel_timing_ms": b["timing_ms"],
            "quality_status": a["status"], "authorizes_product_apply": False}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--serial", required=True)
    parser.add_argument("--parallel", required=True)
    parser.add_argument("--output", required=True)
    args = parser.parse_args()
    result = compare(read_report(args.serial), read_report(args.parallel))
    Path(args.output).write_text(json.dumps(result, indent=2, allow_nan=False)+"\n", encoding="utf-8")
    print(json.dumps(result, indent=2, allow_nan=False))
    if result["status"] not in ("qualified-parity", "matched-negative-outcome"):
        raise SystemExit(2)


if __name__ == "__main__":
    main()
