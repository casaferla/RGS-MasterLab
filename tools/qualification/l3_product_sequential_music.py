"""Opt-in native Sequential witness; one owner, five actions, explicit engine and order."""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import time

from l3_public_music_corpus import ENDPOINT_PAIRS, RATE, digest, prepare, pair_pcm_evidence
from l3_mixed_ordinary_endpoint_evidence import (parse_report, attach_graph_evidence, attach_headroom_evidence,
                                                 SEQUENTIAL_SEQUENCE, LOUDNESS_FIRST_SEQUENCE)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("cache", "corpus", "reports", "exe"):
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("--ffmpeg", required=True)
    parser.add_argument("--case", required=True, choices=[p[0] for p in ENDPOINT_PAIRS])
    parser.add_argument("--engine", choices=("V1", "V2"), default="V1")
    parser.add_argument("--v2-product", action="store_true", help="explicit native Product scope, not research")
    parser.add_argument("--order", choices=("tonal-first", "loudness-first"), default="tonal-first")
    parser.add_argument("--headroom", action="store_true", help="require independent M16 before and after each action")
    args = parser.parse_args()
    if args.v2_product and args.engine != "V2":
        parser.error("Product V2 scope requires V2")
    if args.order == "loudness-first" and args.engine != "V2":
        parser.error("Loudness-first is an explicit V2 research arm")
    sequence = LOUDNESS_FIRST_SEQUENCE if args.order == "loudness-first" else SEQUENTIAL_SEQUENCE
    masks = (8, 1, 2, 4, 1) if args.order == "loudness-first" else (1, 2, 4, 8, 1)
    exe, corpus, reports = args.exe.resolve(), args.corpus.resolve(), args.reports.resolve()
    commit = os.environ.get("GITHUB_SHA", "")
    if not re.fullmatch(r"[a-f0-9]{40}", commit):
        raise ValueError("missing exact build provenance")
    decoder = shutil.which(args.ffmpeg)
    if decoder is None:
        raise ValueError("lossless decoder unavailable")
    case, source, reference, category = next(p for p in ENDPOINT_PAIRS if p[0] == args.case)
    sources, errors = prepare(args.cache.resolve(), corpus, decoder, selected=(source, reference))
    reports.mkdir(parents=True, exist_ok=True)
    record = dict(schema="rgsml.product-sequential-corpus/1", commit=commit,
                  executable_sha256=digest(exe), case=case, source=source, reference=reference,
                  category=category, formal_qualification=False, engine=args.engine, scope="product" if args.v2_product else "native-qualification",
                  sequence=list(sequence), order=args.order, headroom_required=args.headroom, acquisition_errors=errors)
    started = time.monotonic()
    try:
        if source not in sources or reference not in sources:
            raise ValueError("selected pair unavailable")
        record["pair_pcm"] = pair_pcm_evidence(corpus, sources, source, reference)
        env = {k: v for k, v in os.environ.items()
               if not k.startswith(("RGSML_L3_", "RGSML_AM_"))}
        env.update(RGSML_L3_BENCH_SOURCE_WAV=str(corpus / (source + ".wav")),
                   RGSML_L3_BENCH_REFERENCE_WAV=str(corpus / (reference + ".wav")),
                   RGSML_L3_E2E_RATE=str(RATE), QTEST_FUNCTION_TIMEOUT="7200000",
                   RGSML_AM_PAR_REPLAY_MODE="serial",
                   RGSML_L3_CANONICAL_MUSIC_DIAGNOSTIC="1",
                   RGSML_L3_CANONICAL_VIEWMODEL="1",
                   RGSML_L3_MIXED_ORDINARY_SEARCH="1",
                   RGSML_L3_SEQUENTIAL_MUSIC="1",
                   RGSML_L3_FULL_AMOUNT_CONTROL="1")
        if args.engine == "V2":
            env.update(RGSML_L3_SEQUENTIAL_V2="1", RGSML_AM_PAR_IDLE_QUALIFICATION="1")
        if args.v2_product:
            env["RGSML_L3_SEQUENTIAL_V2_PRODUCT"] = "1"
        if args.order == "loudness-first":
            env["RGSML_L3_SEQUENTIAL_LOUDNESS_FIRST"] = "1"
        log = reports / (case + ".txt")
        log.unlink(missing_ok=True)
        run = subprocess.run([str(exe), "nativeMeasuredWinnerUsesRealQtM12AndM13:44k1",
                              "-maxwarnings", "0", "-o", str(log) + ",txt"],
                             env=env, timeout=7200)
        record["exit_code"] = run.returncode
        if log.is_file():
            record["report_sha256"] = digest(log)
        if run.returncode or not log.is_file():
            raise ValueError("Sequential native Product harness failed")
        report = log.read_text(encoding="utf-8", errors="replace")
        if not re.search(r"PASS\s+:.*::nativeMeasuredWinnerUsesRealQtM12AndM13\(44k1\)", report):
            raise ValueError("missing native Product test pass")
        dispatch = re.findall(r"Sequential native qualification dispatch: engine=V2 scope=(\w+) mask=(\d+) cap=(\d+) seeds=(\d+)", report)
        if args.engine == "V2" and dispatch != [("product" if args.v2_product else "qualification", str(m), "32", "16") for m in masks]:
            raise ValueError("V2 action selection or budget not attested")
        if args.engine == "V1" and dispatch:
            raise ValueError("unexpected V2 selection in V1 control")
        record["evidence"] = attach_graph_evidence(parse_report(report, sequence), report)
        if args.headroom:
            attach_headroom_evidence(record["evidence"], report)
        record["harness_pass"] = True
    except (OSError, EOFError, ValueError, KeyError, subprocess.TimeoutExpired) as error:
        record.update(harness_pass=False, error=str(error))
    record["elapsed_seconds"] = round(time.monotonic() - started, 3)
    (reports / "sequential.json").write_text(json.dumps(record, indent=2, allow_nan=False), encoding="utf-8")
    print(json.dumps(record, indent=2, allow_nan=False))
    return 0 if record["harness_pass"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
