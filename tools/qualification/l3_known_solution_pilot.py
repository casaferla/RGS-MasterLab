"""Mission A pilot: isolated native generator, oracle and blind A/B.
No audio is written into report directories. No success threshold is invented.
Exact PCM is sufficient for equivalence; otherwise leave equivalence undecided
until a predeclared descriptor-resolution comparator is qualified.
"""
import argparse
import json
import os
from pathlib import Path
import subprocess
import tempfile

from l3_native_music_rate_fixture import wav_geometry
from l3_music_replay_provenance import sha256_file
from l3_public_music_v2 import rows, one, sha, scores, TERMINALS

ARMS = ("V1-16", "V2-16")
CASES = ("gain", "stereo")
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
    if mode == "generate" and case in CASES:
        env.update(RGSML_L3_KNOWN_SOLUTION_GENERATE=case,
                   RGSML_L3_KNOWN_SOLUTION_OUTPUT=str(reference))
    elif mode in ("oracle", "blind"):
        env.update(REPLAY, RGSML_L3_BENCH_REFERENCE_WAV=str(reference))
        if mode == "oracle" and case in CASES:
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


def attest_oracle(report, generation):
    fixed = matched_pcm(report, generation)
    if rows(report, "V2 AB arm="):
        raise ValueError("oracle executed search")
    row = one(report, "Known solution oracle: ")
    terminal = row.get("terminal")
    if terminal not in ("admissible", "rejected", "unavailable", "fixed_already_satisfies"):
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
    return dict(fixed=fixed, witness=row,
                scores=scores(report, "AB-oracle") if terminal in ("admissible", "rejected") else {})


def attest_blind(report, generation, oracle):
    if matched_pcm(report, generation) != oracle["fixed"]:
        raise ValueError("oracle and blind fixed identity mismatch")
    if "Known solution oracle:" in report or "Known solution generated:" in report:
        raise ValueError("oracle/generator leaked into blind process")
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
                "total": "32", "seed": "16", "idir": "12", "fresh_reserved": "1"}:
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
                or counts["calls"] > 32 or counts["fresh"] > 1
                or counts["receipts"] > counts["calls"] - counts["fresh"]):
            raise ValueError("invalid arm accounting")
        verified = [row for row in rows(report, "V2 AB verified ") if row.get("arm") == arm]
        if terminal == "verified_candidate":
            if len(verified) != 1 or counts["fresh"] != 1 or not sha(verified[0].get("pcm")):
                raise ValueError("missing fresh verification")
            exact = verified[0]["pcm"] == generation["reference"]
            outcome = "exact_pcm_recovered" if exact else "verified_candidate_equivalence_undetermined"
            fresh = scores(report, arm)
        else:
            if verified:
                raise ValueError("fresh witness for negative terminal")
            exact, fresh = False, {}
            outcome = "no_verified_candidate_equivalence_undetermined"
        result[arm] = dict(terminal=terminal, counts=counts, exact_pcm=exact,
                           outcome=outcome, fresh_scores=fresh, fresh_identity=verified or None)
    return dict(fixed_scores=scores(report, "AB-fixed"), arms=result)


def pilot(exe, source, reports):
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
        for index, case in enumerate(CASES):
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
    args = parser.parse_args()
    return 0 if pilot(args.exe, args.source, args.reports) else 1


if __name__ == "__main__":
    raise SystemExit(main())
