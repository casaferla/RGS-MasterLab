#!/usr/bin/env python3
"""Local-only V3/V2 matched refinement corpus runner; no network or publication."""
import argparse
import array
import json
import math
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import wave

PROFILES = {
    "wide": (59257119, "all-domain-eight-axis-private-music-wide-v2", 10),
    "selective": (126365983, "all-domain-six-probe-private-music-wide-v2", 8),
}
REFERENCES = ("ORIGINAL", "BANDLAB_A", "BANDLAB_B")
PARTITIONS = {"development": ("01", "02", "03"), "holdout": ("04", "05")}


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def rows(report, marker, case):
    pattern = re.compile(r"\b" + marker + r" case=" + str(case) + r" (.*)")
    return [dict(re.findall(r"(\w+)=([^\s]+)", m[1]))
            for line in report.splitlines() if (m := pattern.search(line))]


def finite(row, field):
    n = float(row[field])
    require(math.isfinite(n), "nonfinite verified value")
    return n


def parse_report(report, profile):
    case, selector, cap = PROFILES[profile]
    require("Maximum amount of warnings exceeded" not in report, "truncated report")
    require("FAIL!" not in report and "QFATAL" not in report, "native test failed")
    require(re.search(r"\bPASS\s*:.*v3NativeJointKnownGainCompressor\(" +
                      re.escape(selector) + r"\)", report), "selected case did not pass")
    intake = rows(report, "V3_PRIVATE_MUSIC_INPUT", case)
    require(len(intake) == 1, "missing or duplicate WAV intake")
    frames = {name: int(intake[0][name]) for name in ("prepared_frames", "reference_frames")}
    require(all(144000 <= n <= 28800000 for n in frames.values()), "invalid decoded frames")
    outcome = rows(report, "V3_STEREO_ACTUATOR", case)
    require(len(outcome) == 1, "missing or duplicate native outcome")
    result = {"profile": profile, "cap": cap, **frames}
    matches = rows(report, "V3_V2_MATCHED_REFINEMENT", case)
    domains = rows(report, "V3_V2_MATCHED_DOMAINS", case)
    if outcome[0].get("unavailable") == "fixed":
        require(not matches and not domains, "inconsistent Fixed refusal")
        return {**result, "status": "fixed_unavailable"}
    require(len(matches) == 2 and {r["engine"] for r in matches} == {"V2", "V3"},
            "missing or duplicate comparison")
    engines = {}
    for row in matches:
        engine = row["engine"]
        counts = {k: int(row[k]) for k in ("claims", "receipts", "fresh", "verified", "elapsed_us")}
        require(int(row["cap"]) == cap and 0 <= counts["receipts"] <= counts["claims"] <= cap
                and counts["fresh"] in (0, 1) and counts["verified"] in (0, 1)
                and counts["elapsed_us"] >= 0, "native budget accounting")
        d = [v for v in domains if v.get("engine") == engine]
        if counts["verified"]:
            require(counts["fresh"] == 1 and len(d) == 1, "missing verified native domains")
            counts.update(balanced=finite(row, "Jbalanced"), diagnostic=finite(row, "Jdiagnostic"),
                          domains={k: finite(d[0], k) for k in "TDSL"})
        else:
            require(not d, "unverified engine with verified domains")
            counts.update(balanced=None, diagnostic=None, domains=None)
        engines[engine] = counts
    require(all(d.get("engine") in engines for d in domains), "unknown domain record")
    v2, v3 = engines["V2"], engines["V3"]
    for k in ("claims", "receipts", "fresh", "verified"):
        require(int(outcome[0][k]) == v3[k], "V3 outcome mismatch")
    if v3["verified"]:
        require(math.isclose(finite(outcome[0], "Jbalanced"), v3["balanced"],
                             rel_tol=1e-10, abs_tol=1e-12), "V3 selected score mismatch")
    result.update(status="verified_pair" if v2["verified"] and v3["verified"] else "not_both_verified",
                  engines=engines)
    return result


def execute(exe, prepared, reference, profile, timeout, log):
    _, selector, _ = PROFILES[profile]
    env = os.environ.copy()
    env.update(RGS_V3_MUSIC_PREPARED=str(prepared.resolve()),
               RGS_V3_MUSIC_REFERENCE=str(reference.resolve()))
    env.setdefault("QT_QPA_PLATFORM", "offscreen")
    with tempfile.TemporaryDirectory(prefix="rgs-v3-local-") as work:
        cmd = [str(exe), "v3NativeJointKnownGainCompressor:" + selector,
               "-maxwarnings", "0", "-o", "report.txt,txt"]
        proc = subprocess.run(cmd, cwd=work, env=env, stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT, timeout=timeout, check=False)
        report = Path(work) / "report.txt"
        data = report.read_text(encoding="utf-8-sig", errors="replace") if report.exists() else ""
        log.write_text(data, encoding="utf-8")
        return proc.returncode, data


def write_json(path, data):
    temporary = path.with_suffix(".tmp")
    temporary.write_text(json.dumps(data, indent=2, sort_keys=True, allow_nan=False) + "\n",
                         encoding="utf-8")
    temporary.replace(path)


def run_corpus(args):
    profiles = tuple(PROFILES) if args.profile == "both" else (args.profile,)
    require(args.partition != "holdout" or args.profile != "both",
            "choose one frozen profile before evaluating holdout")
    require(args.partition != "holdout" or args.policy_id,
            "holdout requires an explicit frozen policy identifier")
    require(re.fullmatch(r"[A-Za-z0-9._-]{1,80}", args.policy_id) is not None
            if args.policy_id else True, "invalid anonymous policy identifier")
    pairs = []
    for track in PARTITIONS[args.partition]:
        p = args.corpus / (track + "_PREPARED.wav")
        require(p.is_file(), "missing " + track + "_PREPARED.wav")
        for ref in REFERENCES:
            r = args.corpus / (track + "_REF_" + ref + ".wav")
            require(r.is_file(), "missing " + track + "_REF_" + ref + ".wav")
            require(not p.samefile(r), "prepared/reference must be distinct files")
            pairs.append((track, ref, p, r))
    args.output.mkdir(parents=True, exist_ok=False)
    summary = {"schema": "rgsml.v3.private-corpus/1", "partition": args.partition,
               "policy_id": args.policy_id, "scope": "matched_refinement_not_full_automatch",
               "records": []}
    failed = False
    for track, ref, p, r in pairs:
        for profile in profiles:
            label = track + "_" + ref + "_" + profile
            try:
                code, report = execute(args.exe, p, r, profile, args.timeout,
                                       args.output / (label + ".txt"))
                require(code == 0, "native test exit nonzero")
                row = parse_report(report, profile)
            except (ValueError, KeyError, OSError, subprocess.TimeoutExpired) as exc:
                # Do not expose paths, subprocess arguments or exception details
                # in the anonymous shareable summary.
                failed = True
                row = {"profile": profile, "status": "execution_error",
                       "reason": type(exc).__name__}
            summary["records"].append({"track": track, "reference": ref, **row})
            write_json(args.output / "summary.json", summary)
            print(label + " " + row["status"], flush=True)
    return 1 if failed else 0


def write_synthetic_wav(path, rate=48000, seconds=18):
    # Artificial deterministic transport witness, not a musical corpus.
    frames = array.array("h")
    for i in range(rate * seconds):
        t = i / rate
        envelope = 0.42 + 0.22 * math.sin(2 * math.pi * 0.31 * t)
        mid = envelope * (0.32 * math.sin(2 * math.pi * 181 * t) +
                          0.16 * math.sin(2 * math.pi * 1103 * t))
        side = 0.08 * math.sin(2 * math.pi * 413 * t)
        frames.extend((round(32767 * (mid + side)), round(32767 * (mid - side))))
    if sys.byteorder != "little":
        frames.byteswap()
    with wave.open(str(path), "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(frames.tobytes())


def smoke(args):
    args.output.mkdir(parents=True, exist_ok=False)
    with tempfile.TemporaryDirectory(prefix="rgs-v3-synthetic-") as directory:
        p = Path(directory) / "prepared.wav"
        r = Path(directory) / "reference.wav"
        write_synthetic_wav(p)
        r.write_bytes(p.read_bytes())
        for profile in PROFILES:
            code, report = execute(args.exe, p, r, profile, args.timeout,
                                   args.output / (profile + ".txt"))
            require(code == 0, "synthetic WAV transport test failed")
            row = parse_report(report, profile)
            require(row["prepared_frames"] == row["reference_frames"] == 864000,
                    "synthetic transport frame count mismatch")
            print("V3_PRIVATE_WAV_SMOKE " + json.dumps(row, sort_keys=True, allow_nan=False))
        code, report = execute(args.exe, p, Path(directory) / "absent.wav", "wide",
                               args.timeout, args.output / "missing-reference.txt")
        require(code != 0 and "Private WAV pair must be readable full 48 kHz stereo" in report
                and not rows(report, "V3_PRIVATE_MUSIC_INPUT", PROFILES["wide"][0]),
                "missing reference was not explicitly refused")
        print("V3_PRIVATE_WAV_MISSING_REFERENCE_REFUSED")
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    modes = parser.add_subparsers(dest="mode", required=True)
    for name in ("run", "smoke"):
        mode = modes.add_parser(name)
        mode.add_argument("--exe", required=True, type=Path)
        mode.add_argument("--output", required=True, type=Path)
        mode.add_argument("--timeout", type=int, default=3600)
        if name == "run":
            mode.add_argument("--corpus", required=True, type=Path)
            mode.add_argument("--partition", choices=tuple(PARTITIONS), required=True)
            mode.add_argument("--profile", choices=(*PROFILES, "both"), default="both")
            mode.add_argument("--policy-id", default="")
    args = parser.parse_args()
    args.exe = args.exe.resolve()
    try:
        require(args.exe.is_file() and args.timeout > 0, "invalid executable or timeout")
        return run_corpus(args) if args.mode == "run" else smoke(args)
    except (ValueError, KeyError, OSError, subprocess.TimeoutExpired) as exc:
        # Only controlled ValueError messages are safe for console display.
        print(str(exc) if isinstance(exc, ValueError) else type(exc).__name__, file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
