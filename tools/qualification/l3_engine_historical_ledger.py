"""Recover comparable action-level counters from unchanged V1 text reports.

These are measured trial-ledger counts, not a reconstruction of host caps
or render/cache identities. Missing action data remains unavailable.
"""
import re

START = re.compile(r"Mixed ordinary music (verification|negative diagnostics):")
OUTCOME = re.compile(r"Mixed ordinary music (Joint|Sequential-Tonal): outcome=")
TRIALS = re.compile(r"Trials: (\d+) total calls incl\. fresh; ledger: (\d+) seed / (\d+) complement / (\d+) IDIR")
ADDITIONAL = re.compile(r"Additional phases: (\d+) peak repair / (\d+) tonal gain")
OUTCOMES = re.compile(r"Ledger outcomes: (\d+) measured, (\d+) admissible; fresh replay calls: (\d+)")
PARALLEL = re.compile(r"Parallel seed companions: (\d+); serial fallbacks: (\d+)")
IDIR = re.compile(r"IDIR: (\d+) passes, (\d+) accepted changes, stop code (\d+)")


def parse_action_ledgers(report):
    """Match the actual QTest action report, never a global log substring."""
    phases = {}
    pending = None
    active = None
    for line in report.splitlines():
        outcome = OUTCOME.search(line)
        if outcome:
            pending = outcome[1]
            active = None
            if pending in phases:
                raise ValueError("duplicate action ledger outcome")
            phases[pending] = None
        if START.search(line):
            if pending is None:
                raise ValueError("ledger report without action outcome")
            active = {}
            phases[pending] = active
            pending = None
        elif line.startswith(("QINFO", "QWARN", "PASS", "FAIL")):
            active = None
        if active is not None:
            for key, pattern in (("trials", TRIALS), ("additional", ADDITIONAL),
                                 ("outcomes", OUTCOMES), ("parallel", PARALLEL), ("idir", IDIR)):
                match = pattern.search(line)
                if match:
                    if key in active:
                        raise ValueError("duplicate " + key + " ledger record")
                    active[key] = tuple(map(int, match.groups()))
    result = {}
    for phase, raw in phases.items():
        if not raw or "trials" not in raw:
            if raw and any(key in raw for key in ("additional", "outcomes", "parallel", "idir")):
                raise ValueError("partial action trial ledger")
            result[phase] = None
            continue
        if not all(key in raw for key in ("additional", "outcomes", "parallel")):
            raise ValueError("incomplete trial ledger")
        total, seed, complement, idir = raw["trials"]
        repair, gain = raw["additional"]
        measured, admissible, fresh = raw["outcomes"]
        companions, fallback = raw["parallel"]
        evaluations = seed + complement + idir + repair + gain
        if (total != evaluations + fresh or fresh > 1 or measured > evaluations
                or admissible > measured or companions > seed or fallback > seed):
            raise ValueError("unreconciled historical trial ledger")
        if "idir" in raw and raw["idir"][1] > idir:
            raise ValueError("invalid accepted IDIR count")
        result[phase] = dict(total=total, evaluations=evaluations, seed=seed,
                             complement=complement, idir=idir, peak_repair=repair,
                             tonal_gain=gain, measured=measured, admissible=admissible,
                             fresh=fresh, companions=companions, fallbacks=fallback,
                             idir_terminal=list(raw["idir"]) if "idir" in raw else None)
    return result


def compare_action_ledgers(samples):
    """Report exact observed counts separately from unobserved configured caps."""
    expected = {"Joint", "Sequential-Tonal"}
    ledgers = [sample.get("action_ledgers") for sample in samples]
    if not ledgers or any(not item or set(item) != expected or
                          any(value is None for value in item.values()) for item in ledgers):
        return None
    return all(item == ledgers[0] for item in ledgers)
