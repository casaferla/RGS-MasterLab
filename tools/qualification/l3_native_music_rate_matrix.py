"""Reconcile the complete native-rate architecture evidence matrix."""
import argparse
import json
import re
from pathlib import Path

from l3_music_replay_provenance import EXPECTED, sha256_file
from l3_native_music_rate_evidence import verify_report
from l3_native_music_rate_fixture import RATES, expected_frames

ADDITIONAL_RATES = tuple(rate for rate in RATES if rate != 44100)
ARMS = ("ordinary", "protected-p2")


def require_hash(value):
    if not isinstance(value, str) or not re.fullmatch(r"[a-f0-9]{64}", value):
        raise ValueError("invalid SHA256 witness")
    return value


def load(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def reconcile(root, commit, run_id, attempt):
    if not re.fullmatch(r"[a-f0-9]{40}", commit) or run_id <= 0 or attempt <= 0:
        raise ValueError("invalid matrix identity")
    root = Path(root)
    expected = {(rate, arm): f"native-music-{rate}-{arm}-{run_id}-{attempt}"
                for rate in ADDITIONAL_RATES for arm in ARMS}
    actual = {path.name for path in root.iterdir() if path.is_dir()}
    if actual != set(expected.values()):
        raise ValueError("incomplete or unexpected native rate artifact set")
    rows = []
    converter_identity = None
    for rate in ADDITIONAL_RATES:
        same_rate_identity = None
        for arm in ARMS:
            directory = root / expected[(rate, arm)]
            record = load(directory / "qualification.json")
            fixture_path = directory / "fixture.json"
            report_path = directory / "replay.txt"
            fixture = load(fixture_path)
            if (record.get("schema") != "rgsml.native-music-rate-evidence/1"
                    or record.get("commit") != commit or record.get("run_id") != run_id
                    or record.get("run_attempt") != attempt
                    or record.get("fixture_manifest_sha256") != sha256_file(fixture_path)
                    or record.get("report_sha256") != sha256_file(report_path)):
                raise ValueError("wrong commit/run or altered evidence artifact")
            require_hash(record.get("executable_sha256"))
            if (fixture.get("schema") != "rgsml.native-music-rate-fixture/1"
                    or fixture.get("target_rate") != rate
                    or set(fixture.get("roles", {})) != set(EXPECTED)):
                raise ValueError("wrong fixture matrix identity")
            converter = require_hash(fixture.get("converter_sha256"))
            if converter_identity is None:
                converter_identity = converter
            elif converter_identity != converter:
                raise ValueError("matrix converter binary changed between arms")
            probe = (directory / "converter-probe.txt").read_text(encoding="utf-8-sig")
            for probe_rate in RATES:
                marker = f"NATIVE_SRC_PROBE_PASS Fs={probe_rate} channels=2 frames={probe_rate}"
                if sum(line.strip() == marker for line in probe.splitlines()) != 1:
                    raise ValueError("missing or duplicate actual converter probe")
            if fixture["roles"]["prepared"]["derived_sha256"] == fixture["roles"]["reference"]["derived_sha256"]:
                raise ValueError("identical derived inputs in matrix")
            for role, pin in EXPECTED.items():
                entry = fixture["roles"][role]
                if entry.get("original_sha256") != pin:
                    raise ValueError("original identity mismatch")
                require_hash(entry.get("derived_sha256"))
                original = entry["original_geometry"]
                derived = entry["derived_geometry"]
                if (original["channels"] != 2 or derived["channels"] != 2
                        or derived["bits"] != 24 or derived["format"] != "pcm"
                        or derived["rate"] != rate or derived["frames"] <= 0
                        or abs(derived["frames"] - expected_frames(
                            original["frames"], original["rate"], rate)) > 1):
                    raise ValueError("invalid matrix fixture geometry")
            if same_rate_identity is None:
                same_rate_identity = fixture
            elif same_rate_identity != fixture:
                raise ValueError("ordinary and protected arms used different derived audio")
            frames = fixture["roles"]["prepared"]["derived_geometry"]["frames"]
            verified = verify_report(report_path.read_text(encoding="utf-8-sig"),
                                     rate, frames, arm == "protected-p2")
            if any(record.get(key) != value for key, value in verified.items()):
                raise ValueError("matrix qualification record differs from actual report")
            rows.append({"rate": rate, "arm": arm, **verified,
                         "executable_sha256": record["executable_sha256"],
                         "fixture_manifest_sha256": record["fixture_manifest_sha256"],
                         "report_sha256": record["report_sha256"]})
    return {"schema": "rgsml.native-music-rate-matrix/1", "commit": commit,
            "run_id": run_id, "run_attempt": attempt, "rows": rows,
            "converter_sha256": converter_identity,
            "scope": "five derived native rates; original 44.1 kHz live-owner gate separate",
            "status": "complete_derived_matrix"}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("root", "commit", "output"):
        parser.add_argument("--" + key, required=True)
    parser.add_argument("--run-id", type=int, required=True)
    parser.add_argument("--attempt", type=int, required=True)
    args = parser.parse_args()
    result = reconcile(args.root, args.commit, args.run_id, args.attempt)
    Path(args.output).write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
