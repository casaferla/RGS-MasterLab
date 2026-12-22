"""Reanalyse retained PE3 collection reports without re-running audio."""
import argparse
import json
from pathlib import Path
import statistics

from l3_engine_historical_ledger import parse_action_ledgers, compare_action_ledgers
from l3_music_replay_provenance import sha256_file


def analyse(collection, root):
    order = collection["order"]
    samples = collection["samples"]
    if len(samples) != len(order) or [item["arm"] for item in samples] != order:
        raise ValueError("incomplete or misordered collection")
    for i, sample in enumerate(samples, 1):
        report = root / f"{i:02d}-{sample['arm']}.txt"
        if not report.is_file() or sha256_file(report) != sample.get("report_sha256"):
            raise ValueError("missing or changed raw report")
        sample["action_ledgers"] = parse_action_ledgers(report.read_text(encoding="utf-8-sig"))
    usable = collection.get("summary", {}).get("complete_usable_collection") is True
    statistics_by_arm = {}
    if usable:
        for arm in ("A", "B"):
            group = [item for item in samples if item["arm"] == arm]
            wall = [item["wall_ms"] for item in group]
            memory = [item["observed_peak_working_set_bytes"] for item in group]
            if len(group) < 2 or any(x is None or x <= 0 for x in wall + memory):
                raise ValueError("invalid performance sample")
            statistics_by_arm[arm] = {
                "wall_ms_all": wall, "wall_ms_median": statistics.median(wall),
                "wall_ms_range": [min(wall), max(wall)],
                "observed_peak_working_set_bytes_all": memory,
                "observed_peak_working_set_bytes_median": statistics.median(memory),
                "observed_peak_working_set_bytes_range": [min(memory), max(memory)],
            }
    return {
        "schema": "rgsml.engine-ab-retained-analysis/1",
        "usable_collection": usable,
        "functional_witness_exact": collection.get("summary", {}).get("functional_witness_exact"),
        "observed_action_ledger_exact": compare_action_ledgers(samples) if usable else None,
        "samples": [{"arm": item["arm"], "action_ledgers": item["action_ledgers"]} for item in samples],
        "descriptive_performance": statistics_by_arm,
        "evaluation_cap_verified": False,
        "graph_receipt_parity_qualified": False,
        "performance_qualified": False,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--collection", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    record = json.loads(args.collection.read_text(encoding="utf-8-sig"))
    result = analyse(record, args.collection.parent)
    result["collection_sha256"] = sha256_file(args.collection)
    args.output.write_text(json.dumps(result, indent=2, allow_nan=False) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
