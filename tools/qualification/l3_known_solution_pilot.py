"""Mission A pilot: isolated native generator, oracle and blind A/B.
No audio is written into report directories. No success threshold is invented.
Exact PCM or official complete M08 frozen-close evidence can establish recovery.
Without that evidence leave equivalence undecided.
"""
import argparse
import json
import math
import os
from pathlib import Path
import subprocess
import tempfile

from l3_native_music_rate_fixture import wav_geometry
from l3_music_replay_provenance import sha256_file
from l3_public_music_v2 import rows, one, sha, scores, TERMINALS

ARMS = ("V1-16", "V2-16")
PILOT_CASES = ("gain", "stereo")
EXTENDED_CASES = ("peq", "side-eq", "dynamic-eq", "compressor", "transient",
                  "p2", "peq-compressor", "gain-stereo-p2")
CASES = PILOT_CASES + EXTENDED_CASES
REPAIR_CASES = ("peq-cut",)
SUPPORTED_CASES = CASES + REPAIR_CASES + ("peq-multi-cut",)
# Independent second-source campaign: comparable nonboost repair in place
# of the failed standalone boost, never relabel the CI263 exclusion.
SECOND_SOURCE_CASES = tuple("peq-cut" if case == "peq" else case for case in CASES)
TEST = "nativeMeasuredWinnerUsesRealQtM12AndM13:44k1"
COMMON = {
    "RGSML_L3_E2E_RATE": "44100",
    "RGSML_AM_PAR_REPLAY_MODE": "serial",
    "QTEST_FUNCTION_TIMEOUT": "1800000",
}
REPLAY = {
    "RGSML_L3_CANONICAL_MUSIC_DIAGNOSTIC": "1",
    "RGSML_L3_FULL_AMOUNT_CONTROL": "1",
    "RGSML_L3_V2_RESEARCH_AB": "1",
}


def env_for(mode, source, reference=None, case=None):
    env = {k: v for k, v in os.environ.items()
           if not k.startswith(("RGSML_L3_", "RGSML_AM_"))}
    env.update(COMMON)
    env["RGSML_L3_BENCH_SOURCE_WAV"] = str(source)
    if mode == "generate" and case in SUPPORTED_CASES:
        env.update(RGSML_L3_KNOWN_SOLUTION_GENERATE=case,
                   RGSML_L3_KNOWN_SOLUTION_OUTPUT=str(reference))
    elif mode in ("oracle", "blind"):
        env.update(REPLAY, RGSML_L3_BENCH_REFERENCE_WAV=str(reference))
        if mode == "oracle" and case in SUPPORTED_CASES:
            env["RGSML_L3_KNOWN_SOLUTION_ORACLE"] = case
        elif mode == "blind" and case is None:
            env["RGSML_L3_KNOWN_SOLUTION_MATCHED_AB"] = "1"
        else:
            raise ValueError("invalid isolated replay mode")
    else:
        raise ValueError("invalid generator mode")
    return env


def run(exe, env, log):
    completed = subprocess.run([str(exe), TEST, "-maxwarnings", "0", "-o",
                                str(log) + ",txt"], env=env, timeout=1800)
    report = log.read_text(encoding="utf-8-sig", errors="replace")
    if completed.returncode or "Maximum amount of warnings exceeded" in report:
        raise ValueError("native harness failure: " + log.name)
    if "PASS" not in report or "nativeMeasuredWinnerUsesRealQtM12AndM13(44k1)" not in report:
        raise ValueError("missing native test witness")
    return report


def attest_generation(report, case):
    witness = one(report, "Known solution generated: ")
    pcm = one(report, "Known solution PCM: ")
    if (witness.get("case") != case or witness.get("rate") != "44100"
            or witness.get("exact_readback") != "1" or not sha(witness.get("graph"))
            or int(witness["frames"]) <= 0 or set(pcm) != {"source", "reference"}
            or not all(sha(x) for x in pcm.values()) or pcm["source"] == pcm["reference"]):
        raise ValueError("invalid generation witness")
    return dict(graph=witness["graph"], frames=int(witness["frames"]), **pcm)


def matched_pcm(report, generation):
    expected = dict(source=generation["source"], fixed=generation["source"],
                    reference=generation["reference"])
    if one(report, "Known solution replay PCM: ") != expected:
        raise ValueError("prepared/fixed/reference PCM mismatch")
    fixed = one(report, "V2 AB fixed ")
    if not sha(fixed.get("sha256")) or not sha(fixed.get("graph")):
        raise ValueError("missing fixed identity")
    return fixed


def frozen_distances(report, role):
    """Native M08 deadbands and coverage, never inferred from score percentages."""
    selected = [r for r in rows(report, "Known solution distance: ") if r.get("role") == role]
    if not selected:
        return None  # earlier pilot format
    if [r.get("domain") for r in selected] != ["0", "1", "2", "3"]:
        raise ValueError("incomplete or duplicate distance evidence: " + role)
    result = []
    for r in selected:
        flags = ("requested", "current", "complete", "p_close", "c_close")
        if any(r.get(k) not in ("0", "1") for k in flags):
            raise ValueError("invalid native distance flags")
        item = {k: r[k] == "1" for k in flags}
        for key in ("coverage", "baseline", "candidate"):
            value = float(r[key])
            if math.isinf(value) or (math.isfinite(value) and (value < 0 or
                    (key == "coverage" and value > 1))):
                raise ValueError("invalid native distance")
            item[key] = value if math.isfinite(value) else None
        result.append(item)
    return result


def distance_recovery(fixed, candidate):
    """Only compare complete, current, identical reference populations.
    Partial progress is descriptive, not a significance or acceptance threshold.
    """
    if fixed is None or candidate is None:
        return dict(status="equivalence_undetermined")
    def available(row):
        return (all(row[k] for k in ("requested", "current", "complete"))
                and row["coverage"] is not None and row["coverage"] >= .60
                and row["baseline"] is not None and row["candidate"] is not None)
    if len(fixed) != 4 or len(candidate) != 4 or not all(available(r) for r in fixed + candidate):
        return dict(status="equivalence_undetermined")
    if any((f["coverage"], f["baseline"], f["p_close"]) !=
           (c["coverage"], c["baseline"], c["p_close"]) for f, c in zip(fixed, candidate)):
        return dict(status="equivalence_undetermined")
    closer = [i for i, (f, c) in enumerate(zip(fixed, candidate)) if c["candidate"] < f["candidate"]]
    farther = [i for i, (f, c) in enumerate(zip(fixed, candidate)) if c["candidate"] > f["candidate"]]
    newly_close = [i for i, (f, c) in enumerate(zip(fixed, candidate)) if not f["c_close"] and c["c_close"]]
    close = all(c["c_close"] for c in candidate)
    status = ("already_within_native_deadbands" if close and all(f["c_close"] for f in fixed)
              else "native_metric_equivalent" if close
              else "partial_measured_recovery" if closer
              else "no_measured_distance_reduction")
    return dict(status=status, closer=closer, farther=farther, newly_close=newly_close)


def attest_blocked_objective(report):
    if report.count("Known solution blocked complete: unchanged owner, no search or Product publication") != 1:
        raise ValueError("missing blocked-objective isolation witness")
    if "V2 AB arm=" in report or "V2 AB budget " in report:
        raise ValueError("blocked objective executed search")
    records = rows(report, "Known solution blocked objective: ")
    seen = set()
    for row in records:
        domain = int(row["domain"])
        coverage = float(row["coverage"])
        if (domain not in range(4) or domain in seen or int(row["missing"]) <= 0
                or int(row["met"]) <= 0 or int(row["residual"]) != 0
                or not math.isfinite(coverage) or not .60 <= coverage <= 1):
            raise ValueError("invalid native unavailable-objective witness")
        seen.add(domain)
    if not seen:
        raise ValueError("empty blocked objective")
    return records


def attest_oracle(report, generation):
    fixed = matched_pcm(report, generation)
    if rows(report, "V2 AB arm="):
        raise ValueError("oracle executed search")
    row = one(report, "Known solution oracle: ")
    terminal = row.get("terminal")
    if terminal not in ("admissible", "rejected", "unavailable", "fixed_already_satisfies", "objective_unavailable"):
        raise ValueError("invalid oracle terminal")
    if terminal in ("admissible", "rejected"):
        if (row.get("exact_pcm") not in ("0", "1") or not sha(row.get("pcm"))
                or (row["exact_pcm"] == "1") != (row["pcm"] == generation["reference"])
                or any(row.get(k) not in ("0", "1") for k in ("peak_pass", "protected_pass", "stereo_pass"))
                or (terminal == "admissible") != all(row[k] == "1" for k in
                                                     ("peak_pass", "protected_pass", "stereo_pass"))):
            raise ValueError("oracle safety/identity mismatch")
        if report.count("Known solution oracle complete: no search or Product publication") != 1:
            raise ValueError("missing oracle isolation witness")
    fd = frozen_distances(report, "AB-fixed")
    cd = frozen_distances(report, "AB-oracle")
    return dict(fixed=fixed, witness=row,
                scores=scores(report, "AB-oracle") if terminal in ("admissible", "rejected") else {},
                fixed_distances=fd, distances=cd, metric_recovery=distance_recovery(fd, cd),
                blocked_objective=attest_blocked_objective(report) if terminal=="objective_unavailable" else None)


def trial_equivalence(report, arm, fixed, counts):
    """Distinguish a measured equivalent rejected by guards from no witness.
    A missing/failed measurement or unaccounted trial cannot prove absence.
    """
    attempts = [r for r in rows(report, "Known solution trial: ") if r.get("arm") == arm]
    distances = [r for r in rows(report, "Known solution trial distance: ") if r.get("arm") == arm]
    if not attempts and not distances:
        return dict(status="not_instrumented")
    def key(r):
        return r["phase"], int(r["index"])
    by_key = {}
    for d in distances:
        by_key.setdefault(key(d), []).append(d)
    seen, unknown, equivalent, guard_rejected, other_rejected = set(), [], [], [], []
    for trial in attempts:
        k = key(trial)
        if k in seen:
            raise ValueError("duplicate attempt evidence")
        seen.add(k)
        flags = ("measured", "admitted", "observed", "peak_pass", "protected_pass", "stereo_pass")
        if any(trial.get(f) not in ("0", "1") for f in flags):
            raise ValueError("invalid trial evidence")
        raw = by_key.pop(k, [])
        if bool(raw) != (trial["observed"] == "1"):
            raise ValueError("trial distance observation mismatch")
        if trial["measured"] != "1" or not raw:
            unknown.append(k)
            continue
        # Reuse the exact same four-domain parser and comparison.
        synthetic = "\n".join("Known solution distance: role=trial " +
            " ".join(f"{n}={v}" for n, v in d.items() if n not in ("arm", "phase", "index"))
            for d in raw)
        recovery = distance_recovery(fixed, frozen_distances(synthetic, "trial"))
        if recovery["status"] == "equivalence_undetermined":
            unknown.append(k)
        elif recovery["status"] in ("native_metric_equivalent", "already_within_native_deadbands"):
            equivalent.append(k)
            if trial["admitted"] == "0":
                if any(trial[f] == "0" for f in ("peak_pass", "protected_pass", "stereo_pass")):
                    guard_rejected.append(k)
                else:
                    other_rejected.append(k)
    if by_key or len(seen) > counts["calls"]:
        raise ValueError("unreconciled trial distance ledger")
    complete = len(seen) == counts["calls"] and not unknown
    status = ("equivalent_guard_rejected" if guard_rejected else
              "equivalent_observed" if equivalent else
              "no_equivalent_measured" if complete else "inconclusive")
    return dict(status=status, complete=complete, measured_equivalent=equivalent,
                guard_rejected=guard_rejected, other_rejected=other_rejected,
                unknown=unknown, unaccounted=counts["calls"]-len(seen))


def attest_blind(report, generation, oracle=None, native_cap=32):
    # Corpus pairs have no known oracle. Native PCM readback and all
    # matched-arm checks still apply; never infer a reachable solution.
    fixed_identity = matched_pcm(report, generation)
    if oracle is not None and fixed_identity != oracle["fixed"]:
        raise ValueError("oracle and blind fixed identity mismatch")
    if "Known solution oracle:" in report or "Known solution generated:" in report:
        raise ValueError("oracle/generator leaked into blind process")
    blocked_terminal = (oracle is not None and oracle["witness"]["terminal"] == "objective_unavailable") or (
        oracle is None and "Known solution blind: terminal=objective_unavailable calls=0" in report)
    if blocked_terminal:
        terminal = one(report, "Known solution blind: ")
        if terminal != {"terminal":"objective_unavailable", "calls":"0"}:
            raise ValueError("blocked blind terminal mismatch")
        blocked = attest_blocked_objective(report)
        fd = frozen_distances(report, "AB-fixed")
        if oracle is not None and (blocked != oracle.get("blocked_objective") or fd != oracle.get("fixed_distances")):
            raise ValueError("oracle/blind unavailable-objective evidence differs")
        return dict(outcome="objective_unavailable", arms={}, blocked_objective=blocked,
                    fixed_scores=scores(report, "AB-fixed"), fixed_distances=fd)
    if report.count("V2 AB mode=known-solution-matched") != 1:
        raise ValueError("not a matched-only experiment")
    if report.count("V2 AB complete: matched original and Fixed populations, no Product publication") != 1:
        raise ValueError("missing blind completion")
    budgets = rows(report, "V2 AB budget ")
    permissions = rows(report, "Known solution matched policy: ")
    for collection in (budgets, permissions):
        if [row.get("arm") for row in collection] != list(ARMS):
            raise ValueError("missing or duplicate matched arm")
    for row in budgets:
        if {k: row.get(k) for k in ("total", "seed", "idir", "fresh_reserved")} != {
                "total": str(native_cap), "seed": "16", "idir": "12", "fresh_reserved": "1"}:
            raise ValueError("wrong matched budget")
    for row in permissions:
        if any(row.get(k) != "1" for k in ("activation", "band_addition", "ordinary_addition", "serial")):
            raise ValueError("wrong matched permissions")
    summaries = rows(report, "V2 AB arm=")
    # The marker includes arm=, so recover labels from complete lines.
    summary_lines = [line.split("V2 AB arm=", 1)[1] for line in report.splitlines()
                     if "V2 AB arm=" in line]
    if [line.split()[0] for line in summary_lines] != list(ARMS) or len(summaries) != 2:
        raise ValueError("missing native arm summaries")
    result = {}
    for arm, summary in zip(ARMS, summaries):
        terminal = summary["terminal"]
        counts = {k: int(summary[k]) for k in ("seeds", "calls", "receipts", "fresh", "wall_ms")}
        if (terminal not in TERMINALS or summary.get("seed_cap") != "16"
                or any(v < 0 for v in counts.values()) or counts["seeds"] > 16
                or counts["calls"] > native_cap or counts["fresh"] > 1
                or counts["receipts"] > counts["calls"] - counts["fresh"]):
            raise ValueError("invalid arm accounting")
        verified = [row for row in rows(report, "V2 AB verified ") if row.get("arm") == arm]
        if terminal == "verified_candidate":
            if len(verified) != 1 or counts["fresh"] != 1 or not sha(verified[0].get("pcm")):
                raise ValueError("missing fresh verification")
            exact = verified[0]["pcm"] == generation["reference"]
            outcome = "exact_pcm_recovered" if exact else "verified_candidate_equivalence_undetermined"
            fresh = scores(report, arm)
            candidate_distances = frozen_distances(report, arm)
            recovery = distance_recovery(frozen_distances(report, "AB-fixed"), candidate_distances)
            if not exact and recovery["status"] != "equivalence_undetermined":
                outcome = recovery["status"]
        else:
            if verified:
                raise ValueError("fresh witness for negative terminal")
            exact, fresh = False, {}
            candidate_distances = None
            recovery = dict(status="equivalence_undetermined")
            outcome = "no_verified_candidate_equivalence_undetermined"
        result[arm] = dict(terminal=terminal, counts=counts, exact_pcm=exact,
                           outcome=outcome, fresh_scores=fresh, fresh_identity=verified or None,
                           distances=candidate_distances, metric_recovery=recovery,
                           trial_equivalence=trial_equivalence(report, arm,
                               frozen_distances(report, "AB-fixed"), counts))
    fd = frozen_distances(report, "AB-fixed")
    if oracle is not None and fd != oracle.get("fixed_distances"):
        raise ValueError("oracle and blind native distance evidence mismatch")
    return dict(fixed_scores=scores(report, "AB-fixed"), fixed_distances=fd, arms=result)


def pilot(exe, source, reports, cases=PILOT_CASES):
    exe, source, reports = (Path(p).resolve() for p in (exe, source, reports))
    if not exe.is_file() or not source.is_file() or reports.exists():
        raise ValueError("require existing executable/source and a new report directory")
    geometry = wav_geometry(source)
    if geometry["rate"] != 44100 or geometry["frames"] < 60 * 44100:
        raise ValueError("pilot requires full native 44.1 kHz stereo music with sufficient physical duration")
    reports.mkdir(parents=True)
    identity = sha256_file(source)
    manifest = dict(schema="rgsml.known-solution-pilot/1", commit=os.environ.get("GITHUB_SHA"),
                    executable_sha256=sha256_file(exe), source_sha256=identity,
                    source_geometry=geometry, cases=[])
    with tempfile.TemporaryDirectory(prefix="rgsml-known-solution-") as work:
        for index, case in enumerate(cases):
            record = dict(case=case, harness_pass=False)
            manifest["cases"].append(record)
            folder = Path(work) / str(index)
            folder.mkdir()
            reference = folder / "reference.wav"
            try:
                gen = run(exe, env_for("generate", source, reference, case), reports / (case + "-generation.txt"))
                witness = attest_generation(gen, case)
                record.update(generation=witness, reference_sha256=sha256_file(reference))
                oracle = run(exe, env_for("oracle", source, reference, case), reports / (case + "-oracle.txt"))
                record["oracle"] = attest_oracle(oracle, witness)
                if record["oracle"]["witness"]["terminal"] == "fixed_already_satisfies":
                    record["blind"] = dict(outcome="fixed_already_satisfies", arms={})
                else:
                    blind = run(exe, env_for("blind", source, reference), reports / (case + "-blind.txt"))
                    record["blind"] = attest_blind(blind, witness, record["oracle"])
                if sha256_file(source) != identity or sha256_file(reference) != record["reference_sha256"]:
                    raise ValueError("fixture changed between arms")
                record["harness_pass"] = True
            except (OSError, EOFError, ValueError, KeyError, subprocess.TimeoutExpired) as error:
                record["error"] = str(error)
            (reports / "manifest.json").write_text(json.dumps(manifest, indent=2, allow_nan=False), encoding="utf-8")
    print(json.dumps(manifest, indent=2, allow_nan=False))
    return all(row["harness_pass"] for row in manifest["cases"])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("exe", "source", "reports"):
        parser.add_argument("--" + key, required=True, type=Path)
    parser.add_argument("--suite", choices=("pilot", "extended", "all", "second-source"), default="pilot")
    parser.add_argument("--case", choices=SUPPORTED_CASES, help="single preregistered case, no implicit reruns")
    args = parser.parse_args()
    cases = {"pilot": PILOT_CASES, "extended": EXTENDED_CASES, "all": CASES,
             "second-source": SECOND_SOURCE_CASES}[args.suite]
    return 0 if pilot(args.exe, args.source, args.reports, (args.case,) if args.case else cases) else 1


if __name__ == "__main__":
    raise SystemExit(main())
