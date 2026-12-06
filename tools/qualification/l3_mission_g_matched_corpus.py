"""Mission G: one matched V1/V2 comparison per preregistered public pair.
No oracle claims for different songs, no extra refinement or publication.
"""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
from l3_public_music_corpus import PAIRS, RATE, SECONDS, prepare, digest, pair_pcm_evidence
from l3_public_music_v2 import one, sha
from l3_known_solution_pilot import env_for, run, attest_blind
from l3_known_solution_pareto_archive import audit, ARMS


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("exe", "cache", "corpus", "reports"):
        parser.add_argument("--" + key, required=True, type=Path)
    parser.add_argument("--ffmpeg", required=True)
    args = parser.parse_args()
    exe, cache, corpus, reports = (p.resolve() for p in (args.exe, args.cache, args.corpus, args.reports))
    decoder = shutil.which(args.ffmpeg)
    if decoder is None:
        raise ValueError("missing pinned lossless decoder")
    reports.mkdir(parents=True, exist_ok=False)
    sources, errors = prepare(cache, corpus, decoder)
    manifest = dict(schema="rgsml.mission-g-matched-corpus/1", commit=os.environ.get("GITHUB_SHA"),
                    executable_sha256=digest(exe), sources=sources, acquisition_errors=errors,
                    decoder=dict(version=subprocess.run([decoder, "-version"], check=True,
                        capture_output=True, text=True).stdout.splitlines()[0], sha256=digest(Path(decoder))),
                    rate=RATE, seconds=SECONDS, native_budget=32, seed_cap=16,
                    authorizes_apply=False, cases=[])
    for case, source, reference, category in PAIRS:
        record = dict(id=case, source=source, reference=reference, category=category, harness_pass=False)
        manifest["cases"].append(record)
        try:
            if source not in sources or reference not in sources:
                raise ValueError("source acquisition unavailable")
            before = pair_pcm_evidence(corpus, sources, source, reference)
            record["pair_pcm"] = before
            env = env_for("blind", corpus / (source + ".wav"), corpus / (reference + ".wav"))
            report = run(exe, env, reports / (case + "-blind.txt"))
            pcm = one(report, "Known solution replay PCM: ")
            if set(pcm) != {"source", "fixed", "reference"} or not all(sha(x) for x in pcm.values()) or pcm["source"] != pcm["fixed"]:
                raise ValueError("native source identity mismatch")
            record["native_pcm"] = pcm
            record["comparison"] = attest_blind(report, dict(source=pcm["source"], reference=pcm["reference"]))
            record["pareto"] = {arm: audit(report, arm) for arm in ARMS}
            if pair_pcm_evidence(corpus, sources, source, reference) != before:
                raise ValueError("input changed")
            record["harness_pass"] = True
        except (OSError, EOFError, ValueError, KeyError, subprocess.TimeoutExpired) as error:
            record["error"] = str(error)
        (reports / "manifest.json").write_text(json.dumps(manifest, indent=2, allow_nan=False), encoding="utf-8")
    print(json.dumps(manifest, indent=2, allow_nan=False))
    return 0 if not errors and all(c["harness_pass"] for c in manifest["cases"]) else 1


if __name__ == "__main__":
    raise SystemExit(main())
