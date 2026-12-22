"""PE1 functional witness comparison, not PE4 performance or graph parity."""
import argparse
import json
from pathlib import Path


def compare(baseline, candidate, expected_commit):
    for manifest in (baseline, candidate):
        if manifest["schema"] != "rgsml.mixed-ordinary-endpoints/2":
            raise ValueError("wrong endpoint manifest schema")
        if manifest["provenance"]["profile"] != "mixed-ordinary-endpoints":
            raise ValueError("wrong replay profile")
    if candidate["provenance"]["commit"] != expected_commit:
        raise ValueError("candidate SHA mismatch")
    if baseline["provenance"]["wav_sha256"] != candidate["provenance"]["wav_sha256"]:
        raise ValueError("different source/reference WAVs")
    def witness(manifest):
        return {
            "initial": {k: manifest["initial"][k] for k in ("pcm", "slots")},
            "actions": [{k: action[k] for k in
                         ("phase", "outcome", "pcm", "slots", "scores", "applied")}
                        for action in manifest["actions"]],
            "archive_pcm": manifest["archive_pcm"],
            "actual_apply_witnesses": manifest["actual_apply_witnesses"],
            "all_domains_comparable": manifest["all_domains_comparable"],
        }
    before, after = witness(baseline), witness(candidate)
    mismatches = [key for key in before if before[key] != after[key]]
    return {
        "schema": "rgsml.engine-v1-functional-parity/1",
        "baseline_commit": baseline["provenance"]["commit"],
        "candidate_commit": expected_commit,
        "functional_witness_exact": not mismatches,
        "mismatches": mismatches,
        "graph_cross_run_exact": baseline["initial"]["graph_sha256"] == candidate["initial"]["graph_sha256"]
            and [a["graph"]["after"] for a in baseline["actions"]] ==
                [a["graph"]["after"] for a in candidate["actions"]]
            and baseline["archive_graph"] == candidate["archive_graph"],
        "graph_cross_run_gate": "pending typed ID-normalized comparison",
        "performance_gate": "pending repeated V1 baseline",
        "baseline_elapsed_ms": [a["graph"]["elapsed_ms"] for a in baseline["actions"]],
        "candidate_elapsed_ms": [a["graph"]["elapsed_ms"] for a in candidate["actions"]],
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("baseline", "candidate", "expected-commit", "output"):
        parser.add_argument("--" + name, required=True)
    args = parser.parse_args()
    def read(path):
        return json.loads(Path(path).read_text(encoding="utf-8-sig"))
    result = compare(read(args.baseline), read(args.candidate), args.expected_commit)
    Path(args.output).write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(result, sort_keys=True))
    if not result["functional_witness_exact"]:
        raise SystemExit("V1_FUNCTIONAL_WITNESS_MISMATCH")


if __name__ == "__main__":
    main()
