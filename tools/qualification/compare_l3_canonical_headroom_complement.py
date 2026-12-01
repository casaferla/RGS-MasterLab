"""Isolate complement proposals conditional on measured Fixed headroom seeds."""
import argparse
import json
from pathlib import Path
from compare_l3_canonical_music import read_report
from compare_l3_canonical_headroom import compare as compare_headroom
from compare_l3_canonical_complements import compare as compare_complements
from l3_canonical_quality_report import bind_provenance, summary


def compare(baseline, headroom, combined, provenance):
    if provenance.get("profile") not in ("canonical-headroom-complement", "canonical-live-quality"):
        raise ValueError("wrong combined experiment profile")
    gain = compare_headroom(baseline, headroom, provenance)
    conditional = compare_complements(headroom, combined, provenance, baseline_arm="experiment")
    if gain["status"].startswith("incomparable") or conditional["status"].startswith("incomparable"):
        raise ValueError("incomparable headroom/complement arms")
    a, b = (bind_provenance(summary(report), provenance, "experiment") for report in (headroom, combined))
    if not a["fixed_headroom_gain_hypotheses"] or not b["fixed_headroom_gain_hypotheses"]:
        raise ValueError("both conditional arms must use measured headroom")
    delta = conditional.get("achieved_delta_pp")
    nonregressing = None
    if delta is not None and all(x is not None for x in delta.values()):
        nonregressing = all(x >= -1e-9 for x in delta.values()) and delta["Total"] > 1e-9
    return dict(status=conditional["status"], authorizes_product_apply=False,
                headroom_vs_baseline=gain, complement_given_headroom=conditional,
                nonregressing_complement_improvement=nonregressing)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("baseline", "headroom", "combined", "provenance", "output"):
        parser.add_argument("--" + key, required=True)
    args = parser.parse_args()
    provenance = json.loads(Path(args.provenance).read_text(encoding="utf-8-sig"))
    result = compare(read_report(args.baseline), read_report(args.headroom),
                     read_report(args.combined), provenance)
    Path(args.output).write_text(json.dumps(result, indent=2, allow_nan=False)+"\n", encoding="utf-8")
    print(json.dumps(result, indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
