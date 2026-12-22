"""Validate measured Joint/Sequential evidence; never infer Apply from a negative outcome."""
import argparse
import hashlib
import json
import math
import re
from pathlib import Path

LEGACY_SEQUENCE = ("Joint", "Sequential-Tonal")
SEQUENTIAL_SEQUENCE = ("Sequential-1-Tonal", "Sequential-2-Dynamics", "Sequential-3-Stereo",
                       "Sequential-4-Loudness", "Sequential-5-Tonal")
LOUDNESS_FIRST_SEQUENCE = ("Sequential-1-Loudness", "Sequential-2-Tonal", "Sequential-3-Dynamics",
                           "Sequential-4-Stereo", "Sequential-5-Tonal")
PHASE_PATTERN = r"(Joint|Sequential-Tonal|Sequential-[1-5]-(?:Tonal|Dynamics|Stereo|Loudness))"

INITIAL = re.compile(r"Mixed ordinary music: initial PCM=([a-f0-9]{64}) slots=(\d+)$")
ACTION = re.compile(
    r"Mixed ordinary music " + PHASE_PATTERN + r": outcome="
    r"(actual_numerical_pass|no_candidate|no_correction|objective_unavailable) "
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


def parse_report(report, sequence=LEGACY_SEQUENCE):
    """Check exact chronological witnesses, including unchanged PCM on failure.

    The test itself independently verifies M13, protections, graph bindings
    and persistence for each accepted action; this parser does not replace it.
    """
    initial = None
    actions = []
    archive = None
    for line in report.splitlines():
        if "Mixed ordinary music" in line:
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
                if initial is None or archive is not None or len(actions) >= len(sequence):
                    raise ValueError("misordered action witness")
                phase, outcome, unchanged, pcm, raw, count = match.groups()
                if phase != sequence[len(actions)]:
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
                parsed = scores(raw)
                if outcome == "objective_unavailable" and (sequence == LEGACY_SEQUENCE or any(v is not None for v in parsed.values())):
                    raise ValueError("unavailable objective cannot claim scores")
                actions.append(dict(phase=phase, outcome=outcome, pcm=pcm, slots=slots,
                                    scores=parsed, applied=applied))
                continue
            match = ARCHIVE.search(line)
            if match:
                if archive is not None or len(actions) != len(sequence) or match[1] != actions[-1]["pcm"]:
                    raise ValueError("archive does not match final accepted PCM")
                archive = match[1]
    if initial is None or len(actions) != len(sequence) or archive is None:
        raise ValueError("incomplete endpoint evidence")
    return dict(schema="rgsml.mixed-ordinary-endpoints/1", initial=initial, actions=actions,
                archive_pcm=archive, both_applied=all(a["applied"] for a in actions))


GRAPH_INITIAL = re.compile(r"Mixed ordinary graph: initial SHA256=([a-f0-9]{64})$")
GRAPH_ACTION = re.compile(
    r"Mixed ordinary graph " + PHASE_PATTERN + r": before=([a-f0-9]{64}) "
    r"after=([a-f0-9]{64}) elapsed=(\d+):([0-5]\d)\.(\d)$"
)
GRAPH_ARCHIVE = re.compile(
    r"Mixed ordinary graph: archive before=([a-f0-9]{64}) "
    r"reopened=([a-f0-9]{64}) nodes bindings and PCM identical$"
)


def attach_graph_evidence(evidence, report):
    sequence = tuple(action["phase"] for action in evidence["actions"])
    if sequence not in (LEGACY_SEQUENCE, SEQUENTIAL_SEQUENCE, LOUDNESS_FIRST_SEQUENCE):
        raise ValueError("unknown graph sequence")
    """Bind the typed graph and wall clock to the already checked PCM sequence."""
    initial = None
    actions = []
    archive = None
    for line in report.splitlines():
        if "Mixed ordinary graph" not in line:
            continue
        line = line.rstrip()
        match = GRAPH_INITIAL.search(line)
        if match:
            if initial is not None or actions or archive is not None:
                raise ValueError("duplicate or misordered initial graph")
            initial = match[1]
            continue
        match = GRAPH_ACTION.search(line)
        if match:
            if initial is None or archive is not None or len(actions) >= len(sequence):
                raise ValueError("misordered graph action")
            phase, before, after, minutes, seconds, tenths = match.groups()
            action = evidence["actions"][len(actions)]
            prior = actions[-1]["after"] if actions else initial
            if phase != action["phase"] or before != prior:
                raise ValueError("graph Fixed continuity failed")
            if (before != after) != action["applied"]:
                raise ValueError("graph change disagrees with Apply outcome")
            elapsed_ms = int(minutes)*60000 + int(seconds)*1000 + int(tenths)*100
            actions.append(dict(before=before, after=after, elapsed_ms=elapsed_ms))
            continue
        match = GRAPH_ARCHIVE.search(line)
        if match:
            if archive is not None or len(actions) != len(sequence) or match[1] != actions[-1]["after"]:
                raise ValueError("archive graph does not match last accepted action")
            archive = dict(before=match[1], reopened=match[2])
    if initial is None or len(actions) != len(sequence) or archive is None:
        raise ValueError("incomplete typed graph evidence")
    evidence["initial"]["graph_sha256"] = initial
    for action, graph in zip(evidence["actions"], actions):
        action["graph"] = graph
    evidence["archive_graph"] = archive
    evidence["schema"] = "rgsml.mixed-ordinary-endpoints/2" if sequence == LEGACY_SEQUENCE else "rgsml.product-sequential-endpoints/1"
    evidence["all_domains_comparable"] = all(a["scores"]["total"] is not None for a in evidence["actions"])
    # These are evidence flags, not release or V1-freeze authorization.
    evidence["actual_apply_witnesses"] = [a["phase"] for a in evidence["actions"] if a["applied"]]
    if sequence in (SEQUENTIAL_SEQUENCE, LOUDNESS_FIRST_SEQUENCE):
        attach_sequential_deltas(evidence)
    return evidence


def attach_sequential_deltas(evidence):
    """Signed score changes between adjacent measured states, not guessed Fixed."""
    names = ("total", "tonal", "dynamics", "stereo", "loudness")
    previous = None
    first = None
    regressions = []
    for action in evidence["actions"]:
        current = action["scores"]
        domain = action["phase"].rsplit("-", 1)[1].lower()
        if domain not in names[1:]:
            raise ValueError("unknown Sequential domain")
        # A first action has no measured pre-action baseline in this
        # report. Never substitute zero or a different diagnostic owner.
        delta = {k: (current[k] - previous[k] if previous is not None
                     and current[k] is not None and previous[k] is not None else None)
                 for k in names}
        if first is None and any(current[k] is not None for k in names):
            first = current
        action["requested_domain"] = domain
        action["delta_from_previous_action_pp"] = delta
        action["delta_from_first_observed_state_pp"] = {
            k: current[k] - first[k] if first is not None and current[k] is not None
            and first[k] is not None else None for k in names}
        action["cross_domain_regressions_pp"] = {
            k: delta[k] for k in names[1:] if k != domain and delta[k] is not None and delta[k] < -1e-8}
        if action["cross_domain_regressions_pp"]:
            regressions.append(action["phase"])
        previous = current
    evidence["cross_domain_regression_actions"] = regressions
    evidence["first_action_pre_state_measured"] = False


def attach_headroom_evidence(evidence, report):
    """Use only the independent M16 results associated with each action."""
    actions = evidence["actions"]
    current = None
    index = 0
    for line in report.splitlines():
        match = ACTION.search(line.rstrip())
        if match:
            if index >= len(actions) or match[1] != actions[index]["phase"]:
                raise ValueError("unexpected headroom action")
            current = actions[index]
            current["fixed_peak_linear"] = None
            current["actual_peak_linear"] = None
            current["seed_safety"] = None
            index += 1
            continue
        if current is None:
            continue
        for label, key in (("Fixed M16 linear peak: ", "fixed_peak_linear"),
                           ("Actual M16 linear peak: ", "actual_peak_linear")):
            match = re.search(re.escape(label) + r"([^\s]+)$", line.rstrip())
            if match:
                value = float(match[1])
                if current[key] is not None or not math.isfinite(value) or value < 0:
                    raise ValueError("invalid or duplicate independent peak")
                current[key] = value
        safety = re.search(r"Seed safety: observed=(\d+) peak_rejected=(\d+) protected_rejected=(\d+) stereo_rejected=(\d+)$", line.rstrip())
        if safety:
            counts = list(map(int, safety.groups()))
            if current["seed_safety"] is not None or any(n > counts[0] for n in counts[1:]):
                raise ValueError("invalid seed rejection evidence")
            current["seed_safety"] = dict(zip(("observed", "peak_rejected", "protected_rejected", "stereo_rejected"), counts))
    if index != len(actions):
        raise ValueError("incomplete headroom evidence")
    previous = None
    for action in actions:
        fixed = action["fixed_peak_linear"]
        actual = action["actual_peak_linear"]
        if fixed is None:
            raise ValueError("missing independently measured Fixed peak")
        if action["applied"] != (actual is not None):
            raise ValueError("actual peak disagrees with Apply")
        # M16 is independently remeasured; tolerate only tiny numerical
        # variation. The ceiling remains unchanged, even if Fixed exceeds it.
        if previous is not None and not math.isclose(fixed, previous, rel_tol=1e-8, abs_tol=1e-10):
            raise ValueError("M16 continuity disagrees with retained graph")
        after = actual if action["applied"] else fixed
        action["headroom_before_db"] = -20*math.log10(fixed) if fixed > 0 else None
        action["headroom_after_db"] = -20*math.log10(after) if after > 0 else None
        action["headroom_delta_db"] = (action["headroom_after_db"] - action["headroom_before_db"]
            if action["headroom_after_db"] is not None and action["headroom_before_db"] is not None else None)
        previous = after
    return evidence


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report", required=True)
    parser.add_argument("--output", required=True)
    parser.add_argument("--provenance", help="require typed graph witnesses and bind to exact run manifest")
    args = parser.parse_args()
    raw = Path(args.report).read_bytes()
    report = raw.decode("utf-8-sig")
    evidence = parse_report(report)
    if args.provenance:
        manifest = json.loads(Path(args.provenance).read_text(encoding="utf-8-sig"))
        if manifest.get("schema") != "rgsml.music-replay-provenance/1" or manifest.get("profile") != "mixed-ordinary-endpoints":
            raise ValueError("wrong musical run provenance")
        attach_graph_evidence(evidence, report)
        evidence["provenance"] = manifest
        evidence["report_sha256"] = hashlib.sha256(raw).hexdigest()
    Path(args.output).write_text(json.dumps(evidence, indent=2, allow_nan=False) + "\n", encoding="utf-8")
    print("Both endpoint Apply witnesses:", evidence["both_applied"])


if __name__ == "__main__":
    main()
