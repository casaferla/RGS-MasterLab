"""Validate actual canonical ViewModel music replay evidence per native rate."""
import argparse
import json
import re
from pathlib import Path

from l3_music_replay_provenance import EXPECTED, sha256_file
from l3_native_music_rate_fixture import RATES, wav_geometry

TAGS = dict(zip(RATES, ("44k1", "48k", "88k2", "96k", "176k4", "192k")))
REQUIRED = (
    "Canonical ViewModel search: actual startProduct",
    "Canonical ViewModel Apply: actual ordinary DSPs",
    "Canonical ViewModel analyzers: actual PROCESSED Levels, Spectrum and Stereo admitted",
    "Canonical ViewModel analyzers: old measurement stale across Undo/Redo, fresh owner required",
    "Canonical ViewModel history: Undo Redo bit-identical",
    "Canonical ViewModel fine tuning: native ordinary Dynamic EQ and Transient Shaper",
    "Canonical ViewModel fine tuning: ordinary editor",
    "Canonical ViewModel export active M17: exact ordinary predecessor",
    "Canonical ViewModel export F32: explicit consent",
    "Canonical ViewModel export PCM24: independent consent",
    "Canonical ViewModel export rate change: stale master refused",
)


def verify_inputs(manifest, prepared, reference, rate):
    if (manifest.get("schema") != "rgsml.native-music-rate-fixture/1"
            or manifest.get("target_rate") != rate or rate not in TAGS):
        raise ValueError("invalid native fixture manifest")
    converter = manifest.get("converter_sha256")
    if not isinstance(converter, str) or not re.fullmatch(r"[a-f0-9]{64}", converter):
        raise ValueError("invalid converter identity")
    if Path(prepared).resolve() == Path(reference).resolve():
        raise ValueError("aliased native fixture inputs")
    roles = manifest.get("roles", {})
    if set(roles) != set(EXPECTED):
        raise ValueError("missing or unexpected input role")
    for role, path in (("prepared", prepared), ("reference", reference)):
        entry = roles[role]
        actual = wav_geometry(path)
        if (entry.get("original_sha256") != EXPECTED[role]
                or entry.get("derived_sha256") != sha256_file(path)
                or entry.get("derived_geometry") != actual
                or actual["rate"] != rate or actual["channels"] != 2
                or actual["bits"] != 24 or actual["format"] != "pcm"):
            raise ValueError("native fixture identity mismatch: " + role)
    if roles["prepared"]["derived_sha256"] == roles["reference"]["derived_sha256"]:
        raise ValueError("identical derived audio inputs")
    return roles["prepared"]["derived_geometry"]["frames"]


def verify_report(text, rate, frames, protected=False):
    if rate not in TAGS or frames <= 0:
        raise ValueError("invalid expected geometry")
    row = "nativeMeasuredWinnerUsesRealQtM12AndM13(" + TAGS[rate] + ")"
    if "Maximum amount of warnings exceeded" in text or re.search(r"(?m)^\s*FAIL\s*!?", text):
        raise ValueError("failed or truncated QtTest report")
    if len(re.findall(r"(?m)^PASS\s+:.*::" + re.escape(row) + r"\s*$", text)) != 1:
        raise ValueError("missing or duplicate exact QtTest PASS")
    if not re.search(r"(?m)^Totals:.*\b0 failed,", text):
        raise ValueError("missing successful QtTest totals")
    required = list(REQUIRED)
    if protected:
        required += [
            "Canonical ViewModel protected P2: actual start/Apply/M13/Undo/Redo/fine tuning/archive, terminal unchanged",
            "Canonical ViewModel export SRC: native complete SOURCE and OUTPUT EOS",
        ]
    for marker in required:
        if sum(marker in line for line in text.splitlines()) != 1:
            raise ValueError("missing or duplicate evidence: " + marker)
    matches = re.findall(
        r"(?m)Canonical ViewModel Apply native Fs=(\d+) channels=(\d+) frames=(\d+) PCM SHA256=([a-f0-9]{64})\s*$",
        text)
    if len(matches) != 1:
        raise ValueError("missing or duplicate actual PCM witness")
    fs, channels, count, digest = matches[0]
    if (int(fs), int(channels), int(count)) != (rate, 2, frames):
        raise ValueError("post-Apply native geometry mismatch")
    return {"rate": rate, "channels": 2, "frames": frames,
            "processed_pcm_sha256": digest, "protected_p2": protected,
            "status": "qualified_test_path"}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("manifest", "prepared", "reference", "report", "executable", "commit", "run-id", "run-attempt", "output"):
        parser.add_argument("--" + key, required=True)
    parser.add_argument("--rate", type=int, choices=RATES, required=True)
    parser.add_argument("--protected", action="store_true")
    args = parser.parse_args()
    if not re.fullmatch(r"[a-f0-9]{40}", args.commit):
        raise ValueError("invalid checkout commit")
    if int(args.run_id) <= 0 or int(args.run_attempt) <= 0:
        raise ValueError("invalid CI run identity")
    manifest = json.loads(Path(args.manifest).read_text(encoding="utf-8"))
    frames = verify_inputs(manifest, args.prepared, args.reference, args.rate)
    report = Path(args.report)
    result = verify_report(report.read_text(encoding="utf-8-sig"), args.rate, frames, args.protected)
    result.update(schema="rgsml.native-music-rate-evidence/1", commit=args.commit,
                  run_id=int(args.run_id), run_attempt=int(args.run_attempt),
                  executable_sha256=sha256_file(args.executable),
                  report_sha256=sha256_file(report), fixture_manifest_sha256=sha256_file(args.manifest))
    Path(args.output).write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
