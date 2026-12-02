"""Opt-in real Product endpoint witness on the existing licensed corpus.

Separate from the isolated diagnostic sweep. Runs only an explicitly chosen
pair list, on a fresh Product owner per direction. No release authorization.
"""
import argparse
import json
import math
import os
from pathlib import Path
import re
import subprocess
import time
import wave

from l3_public_music_corpus import ENDPOINT_PAIRS, RATE, digest, pair_pcm_evidence

NAMES = ("Total", "Tonal", "Dynamics", "Stereo", "Loudness")


def parse_actual(report):
    if not re.search(r"PASS\s+:.*::nativeMeasuredWinnerUsesRealQtM12AndM13\(44k1\)", report):
        raise ValueError("actual Product QtTest row not passed")
    configurations = re.findall(r"Canonical Product endpoint configuration ([^\r\n]+)", report)
    if configurations != ["total=100 tonal=100 dynamics=100 stereo=100 loudness=100 ceiling_db_tp=0"]:
        raise ValueError("unexpected Product endpoint configuration")
    outcomes = re.findall(r"Canonical Product endpoint outcome=([a-z_]+)", report)
    if len(outcomes) != 1:
        raise ValueError("missing or ambiguous Product endpoint outcome")
    outcome = outcomes[0]
    matches = re.findall(r"Canonical Product endpoint actual pcm=([a-f0-9]{64}) scores=([^\s]+)", report)
    if outcome in ("fixed_already_satisfies", "no_qualified_candidate"):
        if matches:
            raise ValueError("negative Product endpoint contains an Apply witness")
        return dict(outcome=outcome, actual_scores_pct={}, pcm_sha256=None)
    if outcome != "actual_numerical_pass" or len(matches) != 1:
        raise ValueError("no independent actual Product witness")
    sha, encoded = matches[0]
    if report.count("PROCESSED native PCM SHA256: " + sha) != 1:
        raise ValueError("actual PCM identity mismatch")
    if report.count("Canonical actual numerical: 27 bindings, proximity, M16, protected and stereo PASS") != 1:
        raise ValueError("missing independent M13 verdict")
    values = encoded.split(",")
    if len(values) != len(NAMES):
        raise ValueError("invalid five-domain Product witness")
    scores = {}
    for name, value in zip(NAMES, values):
        if value == "unavailable":
            scores[name] = None
        else:
            number = float(value)
            if not math.isfinite(number):
                raise ValueError("nonfinite Product endpoint")
            scores[name] = number
    joint = [scores[name] for name in NAMES[1:]]
    return dict(outcome=outcome, actual_scores_pct=scores, pcm_sha256=sha,
                actual_simultaneous_min_pct=min(joint) if all(v is not None for v in joint) else None)


def compare_diagnostic(record, diagnostic):
    if (record.get("outcome") != "actual_numerical_pass" or diagnostic.get("harness_pass") is not True
            or diagnostic.get("outcome") != "qualified_diagnostic_candidate"):
        return dict(status="incomparable-outcomes", diagnostic_outcome=diagnostic.get("outcome"))
    fresh = diagnostic.get("scores", {}).get("fresh", {})
    actual = record["actual_scores_pct"]
    delta = {}
    for key, name in zip(("total", "0", "1", "2", "3"), NAMES):
        a, b = actual.get(name), fresh.get(key)
        delta[name] = a - b if a is not None and b is not None and math.isfinite(b) else None
    return dict(status="descriptive-only", actual_minus_diagnostic_pp=delta,
                authorizes_numerical_parity=False)


def run_cases(exe, corpus, reports, manifest, selected):
    if manifest.get("schema") != "rgsml.public-corpus/1" or not manifest.get("diagnostic_only"):
        raise ValueError("expected existing diagnostic corpus manifest")
    if (re.fullmatch(r"[a-f0-9]{40}", manifest.get("commit") or "") is None
            or manifest.get("commit") != os.environ.get("GITHUB_SHA")
            or manifest.get("executable_sha256") != digest(exe)):
        raise ValueError("actual Product and diagnostic build provenance differs")
    if not selected or len(set(selected)) != len(selected):
        raise ValueError("select explicit unique directional cases")
    pairs = {case: (source, reference) for case, source, reference, _ in ENDPOINT_PAIRS}
    if any(case not in pairs for case in selected):
        raise ValueError("unknown directional case")
    reports.mkdir(parents=True, exist_ok=True)
    by_case = {c["id"]: c for c in manifest["cases"]}
    if len(by_case) != len(manifest["cases"]):
        raise ValueError("ambiguous diagnostic pair evidence")
    result = dict(schema="rgsml.actual-product-endpoints/1", commit=manifest["commit"],
                  executable_sha256=manifest["executable_sha256"], formal_qualification=False, cases=[])
    for case in selected:
        source, reference = pairs[case]
        record = dict(id=case, source=source, reference=reference)
        result["cases"].append(record)
        log = reports / (case + ".txt")
        started = time.monotonic()
        try:
            geometry = pair_pcm_evidence(corpus, manifest["sources"], source, reference)
            if geometry != by_case[case].get("pair_pcm"):
                raise ValueError("actual Product input differs from diagnostic pair")
            record["pair_pcm"] = geometry
            env = os.environ.copy()
            env.update(RGSML_L3_BENCH_SOURCE_WAV=str(corpus / (source + ".wav")),
                       RGSML_L3_BENCH_REFERENCE_WAV=str(corpus / (reference + ".wav")),
                       RGSML_L3_E2E_RATE=str(RATE), QTEST_FUNCTION_TIMEOUT="4200000",
                       RGSML_AM_PAR_REPLAY_MODE="serial", RGSML_AM_PAR_IDLE_QUALIFICATION="0",
                       RGSML_L3_CANONICAL_MUSIC_DIAGNOSTIC="1", RGSML_L3_CANONICAL_VIEWMODEL="1",
                       RGSML_L3_CANONICAL_PRODUCT_ENDPOINT="1", RGSML_L3_FULL_AMOUNT_CONTROL="1",
                       RGSML_L3_CANONICAL_PRODUCT_PARITY="0", RGSML_L3_CANONICAL_PROTECTED_P2_OWNER="0",
                       RGSML_L3_CANONICAL_VIEWMODEL_SMOKE="0", RGSML_L3_WORK_DYNAMICS_WITNESS="0")
            log.unlink(missing_ok=True)
            run = subprocess.run([str(exe), "nativeMeasuredWinnerUsesRealQtM12AndM13:44k1",
                                  "-maxwarnings", "0", "-o", str(log) + ",txt"], env=env, timeout=4200)
            record["exit_code"] = run.returncode
            if run.returncode or not log.is_file():
                raise ValueError("actual Product harness failed")
            record["report_sha256"] = digest(log)
            record.update(parse_actual(log.read_text(encoding="utf-8", errors="replace")), harness_pass=True)
            record["diagnostic_comparison"] = compare_diagnostic(record, by_case[case])
        except (OSError, EOFError, wave.Error, ValueError, KeyError, subprocess.TimeoutExpired) as error:
            record.update(harness_pass=False, outcome="actual_harness_failed", error=str(error))
        record["elapsed_seconds"] = round(time.monotonic() - started, 3)
        (reports / "actual-endpoints.json").write_text(json.dumps(result, indent=2, allow_nan=False) + "\n", encoding="utf-8")
    return all(c["harness_pass"] for c in result["cases"])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--corpus", type=Path, required=True)
    parser.add_argument("--manifest", type=Path, required=True)
    parser.add_argument("--reports", type=Path, required=True)
    parser.add_argument("--case", action="append", required=True)
    args = parser.parse_args()
    manifest = json.loads(args.manifest.read_text(encoding="utf-8"))
    return 0 if run_cases(args.exe.resolve(), args.corpus.resolve(), args.reports.resolve(), manifest, args.case) else 1


if __name__ == "__main__":
    raise SystemExit(main())
