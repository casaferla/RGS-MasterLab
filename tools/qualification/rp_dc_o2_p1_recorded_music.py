"""Recorded-music O2-P1 qualification, numerical only, no playback.

Use the existing independently pinned CC-BY lossless corpus sources.
Fixed excerpt and pre-injection PCM16 preparation are declared before any
candidate; neither is an AutoHeal correction nor a claim of clean DC.
Only hashes, manifests, diagnostics and numerical witnesses leave temp storage.
"""
import argparse
from array import array
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile
from urllib.parse import quote

from l3_public_music_corpus import BUCKLEY, BUCKLEY_SHA256, LICENSE, acquire, verify_original
from rp_dc_o2_p1_offline_protocol import (
    RATES, CASES, prepare, materialize_product, audit, write_pcm, digest, bounded_bytes,
)

# Fixed source selection and geometry, not selected by candidate score.
SOURCES = ("origami", "eyes")
START_SECONDS = 15
FRAMES = 262144
# s32 -> PCM16 at fixed one-half gain, round nearest/even, no clipping.
DIVISOR = 131072


def prepare_recording(name, cache, work, ffmpeg, decoder_version):
    filename, sha1, author_url = BUCKLEY[name]
    url = "https://commons.wikimedia.org/wiki/Special:FilePath/" + quote(
        filename.replace(" ", "_"), safe="")
    original = cache / (name + ".oga")
    acquire(original, url, "sha1", sha1)
    original_sha = verify_original(original, BUCKLEY_SHA256[name])
    probe = subprocess.run([ffmpeg, "-hide_banner", "-i", str(original)],
                           capture_output=True, text=True, timeout=60)
    match = re.search(r"Audio:\s*flac[^,\n]*,\s*(\d+)\s*Hz,\s*stereo\b", probe.stderr)
    if not match:
        raise ValueError("pinned original is not observed stereo lossless FLAC: " + name)
    rate = int(match.group(1))
    if rate not in RATES:
        raise ValueError("unsupported original native rate: " + name)
    start = rate * START_SECONDS
    payload = subprocess.run(
        [ffmpeg, "-v", "error", "-nostdin", "-i", str(original), "-map", "0:a:0",
         "-af", f"atrim=start_sample={start}:end_sample={start + FRAMES}",
         "-c:a", "pcm_s32le", "-f", "s32le", "pipe:1"],
        check=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=120).stdout
    if len(payload) != FRAMES * 2 * 4:
        raise ValueError("truncated/changed recording geometry: " + name)
    codes = array("i")
    if codes.itemsize != 4:
        raise ValueError("unexpected host integer representation")
    codes.frombytes(payload)
    if sys.byteorder != "little":
        codes.byteswap()
    samples = array("h", (round(code / DIVISOR) for code in codes))
    # Explicit nonconstant check is a data integrity check, not a threshold
    # for audible activity, musical efficacy or automatic repair eligibility.
    if any(min(samples[c::2]) == max(samples[c::2]) for c in range(2)):
        raise ValueError("recording contains constant channel: " + name)
    source = work / "pre-injection.wav"
    write_pcm(source, (rate, 2, FRAMES), samples)
    provenance = {
        "source_id": name, "creator": "Scott Buckley", "title": filename,
        "license": LICENSE, "author_url": author_url, "original_url": url,
        "original_sha256": original_sha, "upstream_sha1": sha1,
        "decoder": decoder_version, "native_rate_hz": rate,
        "excerpt_start_frame": start, "excerpt_frames": FRAMES,
        "decoded_s32_sha256": digest(payload),
        "pre_injection_pcm16_sha256": digest(bounded_bytes(source)),
        "preparation": "native stereo FLAC to s32; fixed half gain, PCM16 nearest-even; no SRC, no clipping",
        "channel_min_codes": [min(samples[c::2]) for c in range(2)],
        "channel_max_codes": [max(samples[c::2]) for c in range(2)],
        "reference_is_dc_free_certified": False,
    }
    freeze = prepare(source, work / "frozen", json.dumps(provenance, sort_keys=True))
    return {"source": provenance, "manifest_sha256": freeze,
            "manifest": json.loads((work / "frozen" / "manifest.json").read_text(encoding="utf-8"))}


def write_report(path, report):
    path.write_text(json.dumps(report, indent=2, sort_keys=True) + "\n", encoding="utf-8")


def run(project, native, ffmpeg, report_path):
    if report_path.exists():
        raise ValueError("new report path required")
    version = subprocess.run([ffmpeg, "-version"], check=True, capture_output=True,
                             text=True, timeout=30).stdout.splitlines()[0]
    report = {"scope": "RECORDED_MUSIC_NUMERICAL_ONLY", "source_ids": list(SOURCES),
              "project_executable_sha256": file_digest(project),
              "native_evaluator_sha256": file_digest(native),
              "ci_commit": __import__("os").environ.get("GITHUB_SHA"),
              "ci_run": __import__("os").environ.get("GITHUB_RUN_ID"),
              "physical_or_perceptual_qualification": False, "production_authority": False,
              "status": "ACQUIRING", "records": []}
    write_report(report_path, report)
    try:
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            cache = root / "cache"
            cache.mkdir()
            # Freeze every reference and case specification first, then
            # create any candidate. The recorded digest is not regenerated
            # after viewing results. CI provenance is not an external issuer.
            for name in SOURCES:
                work = root / name
                work.mkdir()
                record = prepare_recording(name, cache, work, ffmpeg, version)
                report["records"].append(record)
                write_report(report_path, report)
                print(f"AH_O2_MUSIC_FREEZE source={name} manifest={record['manifest_sha256']}", flush=True)
            report["status"] = "FROZEN_BEFORE_CANDIDATES"
            write_report(report_path, report)
            for record in report["records"]:
                name = record["source"]["source_id"]
                work = root / name
                freeze = record["manifest_sha256"]
                record["product"] = materialize_product(
                    work / "frozen", freeze, work / "candidates", project)
                record["independent_native_audit"] = audit(
                    work / "frozen", freeze, work / "candidates", native)
                expected = record["product"]["candidates"]
                actual = {case["case"]: case["candidate_sha256"]
                          for case in record["independent_native_audit"]["cases"]}
                if expected != actual:
                    raise ValueError("Product and independent audit byte binding differs")
                write_report(report_path, report)
                print(f"AH_O2_MUSIC_SOURCE_PASS source={name} cases={len(actual)}", flush=True)
        report["status"] = "NUMERICAL_PASS"
        write_report(report_path, report)
        print(f"AH_O2_P1_RECORDED_MUSIC_PASS sources={len(SOURCES)} cases={len(SOURCES)*len(CASES)}")
    except Exception as exc:
        report["status"] = "NOT_QUALIFIED"
        report["failure"] = str(exc)[:16000]
        write_report(report_path, report)
        raise


def file_digest(path):
    # Executable may be large; stream rather than treating it as audio.
    import hashlib
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--project", type=Path, required=True)
    p.add_argument("--native", type=Path, required=True)
    p.add_argument("--ffmpeg", required=True)
    p.add_argument("--report", type=Path, required=True)
    args = p.parse_args()
    run(args.project, args.native, args.ffmpeg, args.report)
