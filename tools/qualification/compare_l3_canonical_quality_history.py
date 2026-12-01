"""Compare two canonical diagnostic JSON artifacts without running legacy again."""
import argparse
import json
import math
from pathlib import Path
from l3_canonical_quality_report import bind_provenance

COMPARABLE_KEYS = ("sample_rate_hz", "slots", "p2", "amounts", "independent_ceiling_db_tp",
                   "fixed_digest", "caps")


def compare(previous, current):
    for item in (previous, current):
        if item.get("schema") != "rgsml.canonical-music-quality/1" or item.get("authorizes_product_apply") is not False:
            raise ValueError("not a canonical diagnostic quality artifact")
        bind_provenance(item, item["provenance"])
    a, b = previous["provenance"], current["provenance"]
    lines = [f"Canonical quality history: {a['commit'][:8]} -> {b['commit'][:8]}",
             f"Outcome: {previous['status']} -> {current['status']}"]
    mismatches = [k for k in COMPARABLE_KEYS if previous.get(k) != current.get(k)]
    if a["wav_sha256"] != b["wav_sha256"]:
        mismatches.append("wav_sha256")
    if mismatches:
        return lines + ["Not directly comparable: " + ", ".join(mismatches)]
    if previous["status"] != "diagnostic-ready" or current["status"] != "diagnostic-ready":
        return lines + ["No comparable independently conforming pair; no achieved delta."]
    lines.append("Domain | previous raw achieved | current raw achieved | delta pp")
    p, c = previous["fresh_proximity"], current["fresh_proximity"]
    for name in ("Tonal", "Dynamics", "Stereo", "Loudness"):
        left, right = p["domains"][name], c["domains"][name]
        if not (left["requested"] and right["requested"] and left["available"] and right["available"]):
            lines.append(f"{name} | unavailable | unavailable | unavailable")
            continue
        x, y = left["raw_pct"], right["raw_pct"]
        if not math.isfinite(x) or not math.isfinite(y):
            raise ValueError("nonfinite achieved metric")
        lines.append(f"{name} | {x:.6f}% | {y:.6f}% | {y-x:+.6f}")
    x, y = p["complete_total_pct"], c["complete_total_pct"]
    if p["completeness"] == c["completeness"] == 0 and x is not None and y is not None:
        if not math.isfinite(x) or not math.isfinite(y):
            raise ValueError("nonfinite total")
        lines.append(f"Total | {x:.6f}% | {y:.6f}% | {y-x:+.6f}")
    else:
        lines.append("Total | partial/unavailable | partial/unavailable | unavailable")
    lines.append(f"Jtarget: {previous['fresh_target']['raw']:.12g} -> {current['fresh_target']['raw']:.12g}")
    lines.append(f"Attempts: {previous['attempts']['total_attempts']} -> {current['attempts']['total_attempts']}")
    lines.append("Timing: inspect each report; different CI runner resources are not a controlled speed A/B.")
    return lines


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--previous", required=True)
    parser.add_argument("--current", required=True)
    args = parser.parse_args()
    read = lambda path: json.loads(Path(path).read_text(encoding="utf-8-sig"))
    print("\n".join(compare(read(args.previous), read(args.current))))


if __name__ == "__main__":
    main()
