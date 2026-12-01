"""Shared-baseline canonical quality suite; independent diagnostic experiments.

Inconclusive hypotheses are retained rather than mislabelled as improvements.
Structural incompatibility remains a failing qualification contract.
"""
import argparse
import json
from pathlib import Path
from compare_l3_canonical_music import DOMAIN_NAMES, read_report
from compare_l3_canonical_gain_recovery import compare as recovery
from compare_l3_canonical_role_coverage import compare as coverage
from compare_l3_canonical_complements import compare as complement
from compare_l3_canonical_idir import compare as idir
from l3_canonical_quality_report import bind_provenance, summary


def summarize_tradeoffs(outcomes):
    """Only independent, comparable fresh measurements; no clipped percentages."""
    comparable = []
    for name, result in outcomes.items():
        delta = result.get("achieved_delta_pp", {})
        if result["status"] != "measured-comparison" or any(
                delta.get(domain) is None for domain in (*DOMAIN_NAMES, "Total")):
            continue
        comparable.append(dict(arm=name, achieved_delta_pp=delta,
            balanced_target_delta=result["balanced_target_delta"],
            improved_domains=[d for d in DOMAIN_NAMES if delta[d] > 0],
            regressed_domains=[d for d in DOMAIN_NAMES if delta[d] < 0]))
    def dominates(a, b):
        x,y=a["achieved_delta_pp"],b["achieved_delta_pp"]
        return all(x[d] >= y[d] for d in DOMAIN_NAMES) and any(x[d] > y[d] for d in DOMAIN_NAMES)
    return dict(comparable_arms=comparable,
        domain_frontier=[a["arm"] for a in comparable if not any(dominates(b,a) for b in comparable)],
        nonregressing_improvements=[a["arm"] for a in comparable
            if a["improved_domains"] and not a["regressed_domains"]],
        authorizes_product_apply=False)


def compare(baseline, arms, provenance):
    if provenance.get("profile") != "canonical-quality-suite":
        raise ValueError("wrong quality suite profile")
    if set(arms) != {"recovery", "coverage", "complement", "fine", "coupled"}:
        raise ValueError("incomplete or unexpected suite arm set")
    original = bind_provenance(summary(baseline), provenance)
    # Call the same contract used by each independent profile; do not
    # reinterpret an invalid arm as merely a negative musical outcome.
    outcomes = {
        "recovery": recovery(baseline, arms["recovery"], provenance),
        "coverage": coverage(baseline, arms["coverage"], provenance),
        "complement": complement(baseline, arms["complement"], provenance),
        "fine": idir(baseline, arms["fine"], provenance, "fine"),
        "coupled": idir(baseline, arms["coupled"], provenance, "coupled"),
    }
    invalid = [name for name, value in outcomes.items()
               if value["status"] != "measured-comparison" and not value["status"].startswith("inconclusive-")]
    measured = [name for name, value in outcomes.items() if value["status"] == "measured-comparison"]
    return dict(status="incompatible-experiment" if invalid else "diagnostic-suite-complete",
                measured_arms=measured, incompatible_arms=invalid, baseline=original,
                outcomes=outcomes, tradeoffs=summarize_tradeoffs(outcomes), authorizes_product_apply=False)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("baseline", "recovery", "coverage", "complement", "fine", "coupled", "provenance", "output"):
        parser.add_argument("--"+key, required=True)
    args = parser.parse_args()
    provenance = json.loads(Path(args.provenance).read_text(encoding="utf-8-sig"))
    result = compare(read_report(args.baseline),
        {name: read_report(getattr(args,name)) for name in ("recovery","coverage","complement","fine","coupled")},provenance)
    Path(args.output).write_text(json.dumps(result, indent=2, allow_nan=False)+"\n", encoding="utf-8")
    print(json.dumps(result, indent=2, allow_nan=False))
    if result["status"] != "diagnostic-suite-complete":
        raise SystemExit(2)


if __name__ == "__main__":
    main()
