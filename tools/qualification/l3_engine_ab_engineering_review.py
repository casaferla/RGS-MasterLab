"""Review a completed matched V1 collection against predeclared engineering bounds.

This is descriptive engineering review, not statistical or release qualification.
Do not use the historical serial timings as a parallel baseline.
"""
import argparse
import json
import math
import statistics
from pathlib import Path

WALL_LIMIT_PERCENT = 5.0
MEMORY_LIMIT_PERCENT = 10.0


def review(record):
    order = record.get("order")
    samples = record.get("samples", [])
    summary = record.get("summary", {})
    if (record.get("mode") not in ("serial", "parallel") or
            not order or len(order) != len(samples) or
            [s.get("arm") for s in samples] != order or
            summary.get("complete_usable_collection") is not True or
            summary.get("functional_witness_exact") is not True):
        raise ValueError("matched collection incomplete or functional parity unavailable")
    arms = {}
    for arm in ("A", "B"):
        group = [s for s in samples if s["arm"] == arm]
        if len(group) < 2:
            raise ValueError("at least two repetitions per arm required")
        if any(s.get("exit_code") != 0 or s.get("timed_out") or
               not s.get("execution_witness", {}).get("witnessed") or
               s["execution_witness"].get("mode") != record["mode"] for s in group):
            raise ValueError("unusable or wrong-mode sample")
        data = {}
        for key in ("wall_ms", "observed_peak_working_set_bytes"):
            vals = [s.get(key) for s in group]
            if any(type(x) not in (int, float) or not math.isfinite(x) or x <= 0 for x in vals):
                raise ValueError("missing or invalid performance data")
            data[key] = {"all": vals, "median": statistics.median(vals),
                         "range": [min(vals), max(vals)]}
        arms[arm] = data
    if len(arms["A"]["wall_ms"]["all"]) != len(arms["B"]["wall_ms"]["all"]):
        raise ValueError("unequal repetitions")
    wall = 100.0 * (arms["B"]["wall_ms"]["median"] / arms["A"]["wall_ms"]["median"] - 1.0)
    mem = 100.0 * (arms["B"]["observed_peak_working_set_bytes"]["median"] /
                   arms["A"]["observed_peak_working_set_bytes"]["median"] - 1.0)
    return dict(schema="rgsml.engine-ab-engineering-review/1", mode=record["mode"], arms=arms,
                wall_overhead_percent=wall, working_set_overhead_percent=mem,
                wall_limit_percent=WALL_LIMIT_PERCENT, working_set_limit_percent=MEMORY_LIMIT_PERCENT,
                within_provisional_bounds=wall <= WALL_LIMIT_PERCENT and mem <= MEMORY_LIMIT_PERCENT,
                statistical_qualification=False, release_qualified=False,
                evaluation_cap_verified=False, graph_receipt_parity_qualified=False)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--collection", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    result = review(json.loads(args.collection.read_text(encoding="utf-8-sig")))
    args.output.write_text(json.dumps(result, indent=2, allow_nan=False) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
