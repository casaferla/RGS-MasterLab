"""Descriptive V1/V2 comparison of authenticated real Sequential reports."""
import argparse
import json
import math
from pathlib import Path
import re

from l3_mixed_ordinary_endpoint_evidence import SEQUENTIAL_SEQUENCE, LOUDNESS_FIRST_SEQUENCE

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


def compare_order(late, early):
    """Same V2, same input and action multiset; compare by domain occurrence."""
    for record, order, sequence in (
            (late, "tonal-first", SEQUENTIAL_SEQUENCE),
            (early, "loudness-first", LOUDNESS_FIRST_SEQUENCE)):
        if (record.get("schema") != "rgsml.product-sequential-corpus/1"
                or record.get("engine") != "V2" or record.get("order") != order
                or record.get("harness_pass") is not True
                or record.get("headroom_required") is not True
                or record.get("formal_qualification") is not False
                or record.get("sequence") != list(sequence)):
            raise ValueError("missing measured V2 order witness")
        evidence = record["evidence"]
        if (evidence["schema"] != "rgsml.product-sequential-endpoints/1"
                or tuple(a["phase"] for a in evidence["actions"]) != sequence):
            raise ValueError("wrong order evidence")
    for key in ("case", "source", "reference", "pair_pcm"):
        if late.get(key) is None or late[key] != early.get(key):
            raise ValueError("different order comparison input: " + key)
    if late["evidence"]["initial"] != early["evidence"]["initial"]:
        raise ValueError("different initial Fixed PCM or graph")
    # Cross-revision comparisons require a separate exact runtime provenance
    # attestation; a CI-only profile change may legitimately change commit SHA.
    def by_occurrence(record):
        counts, result = {}, {}
        for action in record["evidence"]["actions"]:
            domain = action["phase"].rsplit("-", 1)[1].lower()
            counts[domain] = counts.get(domain, 0) + 1
            result[(domain, counts[domain])] = action
        return result
    def delta(a, b):
        return a - b if a is not None and b is not None else None
    left, right = by_occurrence(late), by_occurrence(early)
    if set(left) != set(right):
        raise ValueError("different action multiset")
    rows = []
    for key, l in left.items():
        r = right[key]
        rows.append(dict(domain=key[0], occurrence=key[1],
            late_phase=l["phase"], early_phase=r["phase"],
            late_outcome=l["outcome"], early_outcome=r["outcome"],
            headroom_before_early_minus_late_db=delta(r["headroom_before_db"], l["headroom_before_db"]),
            headroom_after_early_minus_late_db=delta(r["headroom_after_db"], l["headroom_after_db"]),
            late_seed_safety=l["seed_safety"], early_seed_safety=r["seed_safety"],
            early_minus_late_scores_pp={d: delta(r["scores"][d], l["scores"][d]) for d in DOMAINS}))
    lfinal, rfinal = late["evidence"]["actions"][-1], early["evidence"]["actions"][-1]
    return dict(schema="rgsml.sequential-order-comparison/1", case=late["case"],
        late_commit=late["commit"], early_commit=early["commit"],
        same_commit=late["commit"] == early["commit"], descriptive_only=True,
        identical_initial_state=True, actions=rows,
        final_early_minus_late_pp={d: delta(rfinal["scores"][d], lfinal["scores"][d]) for d in DOMAINS})


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("v1", "v2", "output"):
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("--order-comparison", action="store_true", help="compare late vs early Loudness (both V2)")
    args = parser.parse_args()
    comparator = compare_order if args.order_comparison else compare
    result = comparator(json.loads(args.v1.read_text(encoding="utf-8-sig")),
                        json.loads(args.v2.read_text(encoding="utf-8-sig")))
    args.output.write_text(json.dumps(result, indent=2, allow_nan=False) + "\n", encoding="utf-8")
    print(json.dumps(result, indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
