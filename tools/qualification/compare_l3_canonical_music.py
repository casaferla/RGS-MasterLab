"""Diagnostic comparison, never an M10/M12/M13 authority or quality gate."""
import argparse
import math
import re
from pathlib import Path


PREFIX = "Canonical music "
DOMAIN_NAMES = ("Tonal", "Dynamics", "Stereo", "Loudness")


def read_report(path):
    raw = Path(path).read_bytes()
    if raw.startswith((b"\xff\xfe", b"\xfe\xff")):
        return raw.decode("utf-16")
    return raw.decode("utf-8-sig")


def entries(report, kind, role=None):
    rows = []
    for line in report.splitlines():
        marker = PREFIX + kind + " "
        if marker not in line:
            continue
        row = dict(re.findall(r"([a-zA-Z0-9_]+)=([^\s]+)", line.split(marker, 1)[1]))
        if role is None or row.get("role") == role:
            rows.append(row)
    return rows


def one(rows, label):
    if len(rows) != 1:
        raise ValueError(f"{label}: expected exactly one record, found {len(rows)}")
    return rows[0]


def finite(row, key):
    value = float(row[key])
    if not math.isfinite(value):
        raise ValueError(f"{key}: nonfinite")
    return value


def domains(report, kind, role):
    result = {}
    for row in entries(report, kind, role):
        idx = int(row["domain"])
        if idx not in range(4) or idx in result:
            raise ValueError(f"{role} {kind}: invalid or repeated domain")
        result[idx] = row
    if set(result) != set(range(4)):
        raise ValueError(f"{role} {kind}: incomplete domain population")
    return result


def same(a, b):
    # Text report precision is 12 significant digits; no M13 tolerance
    # or eligibility boundary is altered by this diagnostic check.
    return math.isclose(a, b, rel_tol=1e-9, abs_tol=1e-9)


def optional_number(row, key):
    value = float(row[key])
    if math.isnan(value):
        return None
    if not math.isfinite(value):
        raise ValueError(f"{key}: infinite")
    return value


def fingerprint(report, role):
    value = one(entries(report, "fingerprint", role), role + " fingerprint")["sha256"]
    if re.fullmatch(r"[a-fA-F0-9]{64}", value) is None:
        raise ValueError(f"{role}: invalid numerical digest")
    return value.lower()


def fixed_metrics(report, role):
    target = one(entries(report, "target", role), role + " target")
    if target["measured"] != "1":
        raise ValueError(f"{role}: unmeasured Fixed")
    loss = domains(report, "loss", role)
    proximity = domains(report, "proximity", role)
    values = [finite(target, "raw")]
    for d in range(4):
        values.extend((optional_number(loss[d], "raw"), optional_number(loss[d], "coverage")))
        if proximity[d]["requested"] != "1" or proximity[d]["available"] != "1":
            raise ValueError(f"{role}: required domain unavailable")
        values.extend((finite(proximity[d], "raw_pct"), finite(proximity[d], "coverage")))
    return values


def compare(legacy, canonical):
    if PREFIX + "fixed already satisfies=1" in canonical:
        if entries(canonical, "result"):
            raise ValueError("Fixed already satisfies but candidate search was reported")
        return ["Canonical Fixed already satisfies requested targets; no candidate comparison."]
    legacy_fixed = fixed_metrics(legacy, "legacy_fixed")
    ordinary_fixed = fixed_metrics(canonical, "fixed")
    same_digest = fingerprint(legacy, "legacy_fixed") == fingerprint(canonical, "fixed")
    comparable = same_digest and all(
        a is None and b is None or a is not None and b is not None and same(a, b)
        for a, b in zip(legacy_fixed, ordinary_fixed)
    )
    lines = ["Canonical vs legacy music (diagnostic, not equal-work A/B)",
             f"Fixed numerical baseline comparable: {'yes' if comparable else 'no'}"]
    begin = one(entries(canonical, "begin"), "canonical begin")
    result = one(entries(canonical, "result"), "canonical result")
    cap = int(begin["total_cap"])
    seed = int(result["seed_trials"])
    idir = int(result["idir_trials"])
    qualification = int(result["qualification_attempts"])
    fresh = int(result["fresh_attempts"])
    attempts = int(result["total_attempts"])
    if not (0 <= seed <= int(begin["seed_cap"]) and 0 <= idir <= int(begin["refinement_cap"])
            and qualification == seed + idir and 0 <= fresh <= int(begin["fresh_cap"])
            and attempts == qualification + fresh <= cap):
        raise ValueError("inconsistent canonical attempt accounting")
    lines.append(f"Canonical attempts: {attempts}/{cap} (seed {seed}, IDIR {idir}, fresh {fresh})")
    if result["cancelled"] != "0":
        raise ValueError("canonical diagnostic cancelled")
    if result["ready"] != "1":
        lines.append("No independently verified diagnostic candidate; no achieved delta reported.")
        return lines
    if fresh != 1 or result["no_improvement"] != "0" or result["refinement_unavailable"] != "0":
        raise ValueError("ready candidate lacks independent successful replay")
    if not comparable:
        lines.append("Different measured Fixed baseline; do not compare achieved values.")
        return lines
    by_domain = domains(canonical, "proximity", "fresh")
    legacy_achieved = {}
    for d, val in re.findall(r"Achieved domain (\d+):\s*([-+0-9.eE]+)%", legacy):
        idx = int(d)
        if idx in legacy_achieved or idx not in range(4):
            raise ValueError("duplicate or invalid legacy achieved domain")
        legacy_achieved[idx] = float(val)
    if set(legacy_achieved) != set(range(4)) or not all(map(math.isfinite, legacy_achieved.values())):
        raise ValueError("incomplete legacy verified achieved population")
    lines.append("Domain | legacy M13 verified | canonical fresh diagnostic | delta pp")
    for d, name in enumerate(DOMAIN_NAMES):
        row = by_domain[d]
        if row["requested"] != "1" or row["available"] != "1":
            lines.append(f"{name} | {legacy_achieved[d]:.6f}% | unavailable | unavailable")
            continue
        value = finite(row, "raw_pct")
        lines.append(f"{name} | {legacy_achieved[d]:.6f}% | {value:.6f}% | {value-legacy_achieved[d]:+.6f}")
    legacy_total = re.findall(r"Achieved total:\s*([-+0-9.eE]+)%", legacy)
    canonical_total = one(entries(canonical, "total", "fresh"), "fresh total")
    # Completeness enum: complete == 0. Never label partial as total.
    if len(legacy_total) != 1:
        raise ValueError("legacy verified total missing or repeated")
    if canonical_total["completeness"] == "0":
        value = finite(canonical_total, "raw_pct")
        previous = float(legacy_total[0])
        if not math.isfinite(previous):
            raise ValueError("legacy total nonfinite")
        lines.append(f"Total | {previous:.6f}% | {value:.6f}% | {value-previous:+.6f}")
    else:
        lines.append("Total | legacy verified | partial/unavailable | unavailable")
    return lines


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--legacy", required=True)
    parser.add_argument("--canonical", required=True)
    args = parser.parse_args()
    for line in compare(read_report(args.legacy), read_report(args.canonical)):
        print(line)


if __name__ == "__main__":
    main()
