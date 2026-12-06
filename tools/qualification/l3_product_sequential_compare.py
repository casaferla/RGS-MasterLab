"""Descriptive V1/V2 comparison of authenticated real Sequential reports."""
import argparse
import json
import math
from pathlib import Path
import re

from l3_mixed_ordinary_endpoint_evidence import SEQUENTIAL_SEQUENCE

DOMAINS = ("total", "tonal", "dynamics", "stereo", "loudness")


def compare(v1, v2):
    for record, engines in ((v1, ("V1", "V1 Product")), (v2, ("V2",))):
        if (record.get("schema") != "rgsml.product-sequential-corpus/1"
                or record.get("harness_pass") is not True
                or record.get("formal_qualification") is not False
                or record.get("engine") not in engines
                or not re.fullmatch(r"[a-f0-9]{40}", record.get("commit", ""))
                or not re.fullmatch(r"[a-f0-9]{64}", record.get("report_sha256", ""))
                or not re.fullmatch(r"[a-f0-9]{64}", record.get("executable_sha256", ""))
                or record.get("sequence") != list(SEQUENTIAL_SEQUENCE)):
            raise ValueError("invalid or unqualified Sequential witness")
        evidence = record["evidence"]
        if (evidence["schema"] != "rgsml.product-sequential-endpoints/1"
                or tuple(a["phase"] for a in evidence["actions"]) != SEQUENTIAL_SEQUENCE):
            raise ValueError("wrong Sequential evidence")
        for action in evidence["actions"]:
            score = action["scores"]
            if set(score) != set(DOMAINS) or any(
                    v is not None and (not math.isfinite(v) or v > 100.0 + 1e-8)
                    for v in score.values()):
                raise ValueError("invalid score population")
    for key in ("case", "source", "reference", "pair_pcm"):
        if v1.get(key) is None or v1[key] != v2.get(key):
            raise ValueError("different input " + key)
    if v1["evidence"]["initial"] != v2["evidence"]["initial"]:
        raise ValueError("different initial Fixed PCM or graph")
    actions = []
    for before, after in zip(v1["evidence"]["actions"], v2["evidence"]["actions"]):
        delta = {d: (after["scores"][d] - before["scores"][d]
                     if after["scores"][d] is not None and before["scores"][d] is not None
                     else None) for d in DOMAINS}
        actions.append(dict(phase=before["phase"], v1_outcome=before["outcome"],
                            v2_outcome=after["outcome"], v1_scores=before["scores"],
                            v2_scores=after["scores"], v2_minus_v1_pp=delta,
                            v1_elapsed_ms=before["graph"]["elapsed_ms"],
                            v2_elapsed_ms=after["graph"]["elapsed_ms"],
                            v1_slots=before["slots"], v2_slots=after["slots"]))
    return dict(schema="rgsml.sequential-comparison/1", case=v1["case"],
                v1_commit=v1["commit"], v2_commit=v2["commit"],
                identical_initial_state=True, equal_budget=False,
                authorizes_product_default_change=False,
                policy_note="V1 Product budget 16/8; V2 qualification budget 32/16, parallel requested; descriptive only",
                actions=actions, final_delta_pp=actions[-1]["v2_minus_v1_pp"],
                v1_apply_count=len(v1["evidence"]["actual_apply_witnesses"]),
                v2_apply_count=len(v2["evidence"]["actual_apply_witnesses"]))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("v1", "v2", "output"):
        parser.add_argument("--" + name, type=Path, required=True)
    args = parser.parse_args()
    result = compare(json.loads(args.v1.read_text(encoding="utf-8-sig")),
                     json.loads(args.v2.read_text(encoding="utf-8-sig")))
    args.output.write_text(json.dumps(result, indent=2, allow_nan=False) + "\n", encoding="utf-8")
    print(json.dumps(result, indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
