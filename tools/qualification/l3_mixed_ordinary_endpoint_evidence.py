"""Validate measured Joint/Sequential evidence; never infer Apply from a negative outcome."""
import argparse
import json
import math
import re
from pathlib import Path

INITIAL = re.compile(r"Mixed ordinary music: initial PCM=([a-f0-9]{64}) slots=(\d+)$")
ACTION = re.compile(
    r"Mixed ordinary music (Joint|Sequential-Tonal): outcome="
    r"(actual_numerical_pass|no_candidate|no_correction) "
    r"(unchanged )?PCM=([a-f0-9]{64}) scores=([^\s]+) slots=(\d+)$"
)
ARCHIVE = re.compile(r"Mixed ordinary music: archive reopened exact IDs bindings PCM=([a-f0-9]{64})$")


def scores(value):
    items = value.split(",")
    if len(items) != 5:
        raise ValueError("expected Total/Tonal/Dynamics/Stereo/Loudness")
    parsed = [None if item == "unavailable" else float(item) for item in items]
    if any(item is not None and not math.isfinite(item) for item in parsed):
        raise ValueError("nonfinite proximity")
    # M08: raw proximity is at most 100%, may be negative without a
    # lower bound; a global result is the equally weighted four-domain
    # mean only when all four domains are comparable.
    if any(item is not None and item > 100.0 + 1e-8 for item in parsed):
        raise ValueError("proximity exceeds the M08 upper bound")
    complete = all(item is not None for item in parsed[1:])
    if complete != (parsed[0] is not None):
        raise ValueError("Total completeness disagrees with domain availability")
    if complete and not math.isclose(parsed[0], sum(item * 0.25 for item in parsed[1:]),
                                     rel_tol=1e-10, abs_tol=1e-8):
        raise ValueError("Total is not the measured four-domain mean")
    return dict(zip(("total", "tonal", "dynamics", "stereo", "loudness"), parsed))


def parse_report(report):
    """Check exact chronological witnesses, including unchanged PCM on failure.

    The test itself independently verifies M13, protections, graph bindings
    and persistence for each accepted action; this parser does not replace it.
    """
    initial = None
    actions = []
    archive = None
    for line in report.splitlines():
        if "Mixed ordinary music:" in line or "Mixed ordinary music Joint:" in line or "Mixed ordinary music Sequential-Tonal:" in line:
            line = line.rstrip()
            match = INITIAL.search(line)
            if match:
                if initial is not None or actions or archive is not None:
                    raise ValueError("duplicate or misordered initial witness")
                initial = dict(pcm=match[1], slots=int(match[2]))
                if initial["slots"] < 6:
                    raise ValueError("invalid initial graph")
                continue
            match = ACTION.search(line)
            if match:
                if initial is None or archive is not None or len(actions) >= 2:
                    raise ValueError("misordered action witness")
                phase, outcome, unchanged, pcm, raw, count = match.groups()
                if phase != ("Joint", "Sequential-Tonal")[len(actions)]:
                    raise ValueError("wrong endpoint sequence")
                prior = actions[-1] if actions else initial
                slots = int(count)
                applied = outcome == "actual_numerical_pass"
                if slots < prior["slots"]:
                    raise ValueError("retained graph shrank")
                if applied and unchanged:
                    raise ValueError("inconsistent applied outcome")
                if not applied and (not unchanged or pcm != prior["pcm"] or slots != prior["slots"]):
                    raise ValueError("negative endpoint changed Fixed")
                actions.append(dict(phase=phase, outcome=outcome, pcm=pcm, slots=slots,
                                    scores=scores(raw), applied=applied))
                continue
            match = ARCHIVE.search(line)
            if match:
                if archive is not None or len(actions) != 2 or match[1] != actions[-1]["pcm"]:
                    raise ValueError("archive does not match final accepted PCM")
                archive = match[1]
    if initial is None or len(actions) != 2 or archive is None:
        raise ValueError("incomplete endpoint evidence")
    return dict(schema="rgsml.mixed-ordinary-endpoints/1", initial=initial, actions=actions,
                archive_pcm=archive, both_applied=all(a["applied"] for a in actions))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report", required=True)
    parser.add_argument("--output", required=True)
    args = parser.parse_args()
    evidence = parse_report(Path(args.report).read_text(encoding="utf-8-sig"))
    Path(args.output).write_text(json.dumps(evidence, indent=2, allow_nan=False) + "\n", encoding="utf-8")
    print("Both endpoint Apply witnesses:", evidence["both_applied"])


if __name__ == "__main__":
    main()
