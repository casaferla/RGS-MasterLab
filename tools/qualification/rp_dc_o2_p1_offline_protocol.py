"""O2-P1 bounded known-addition qualification, offline only.

Reference means the independent PRE-INJECTION PCM, not a certified DC-free
recording. No product issuer, permission to monitor, or perceptual claim.
Only caller-selected whole PCM16 taps; no crop, gain, clipping or conversion.
"""
import argparse
from array import array
import hashlib
import io
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import wave

RATES = (44100, 48000, 88200, 96000, 176400, 192000)
MAX_FRAMES = 480000
# All operations are fixed before any candidate is available, in PCM16 codes.
# Correct direction, wrong direction, zero-compatible negative, no evidence,
# no-op, and hard impact failure; no inferred offset from RAW.
CASES = (
    ("correct", "biased", 32, True, (1, 1, 1, 1, 1, -1, -1)),
    ("wrong_sign", "biased", -32, True, (1, 1, 2, 3, 1, 1, 1)),
    ("zero_bias", "zero", 32, True, (1, 1, 2, 3, 1, 1, 1)),
    ("missing_evidence", "biased", 32, False, (1, 0, 0, 0, 0, 0, 0)),
    ("no_op", "biased", 0, True, (1, 1, 1, 1, 1, 0, 0)),
    ("over_impact", "biased", 512, True, (2, 1, 2, 3, 1, 1, 1)),
)


def digest(payload):
    return hashlib.sha256(payload).hexdigest()


def bounded_bytes(path):
    # One immutable read for both the digest and decoder; no unbounded
    # read or hash/decode race even when a file is replaced during audit.
    limit = MAX_FRAMES * 4 + 65536
    with path.open("rb") as f:
        payload = f.read(limit + 1)
    if len(payload) > limit:
        raise ValueError("input container exceeds qualification bound")
    return payload


def decode_pcm(payload):
    with wave.open(io.BytesIO(payload), "rb") as wav:
        channels, rate, count = wav.getnchannels(), wav.getframerate(), wav.getnframes()
        if (channels not in (1, 2) or rate not in RATES or
                not 0 < count <= MAX_FRAMES or wav.getsampwidth() != 2 or
                wav.getcomptype() != "NONE"):
            raise ValueError("requires bounded whole-tap native PCM16 mono/stereo")
        payload = wav.readframes(count)
        if len(payload) != count * channels * 2:
            raise ValueError("truncated PCM")
    samples = array("h")
    samples.frombytes(payload)
    if sys.byteorder != "little":
        samples.byteswap()
    return (rate, channels, count), samples


def read_pcm(path):
    return decode_pcm(bounded_bytes(path))


def write_pcm(path, geometry, samples):
    rate, channels, count = geometry
    if len(samples) != channels * count:
        raise ValueError("geometry mismatch")
    codes = array("h", samples)
    if sys.byteorder != "little":
        codes.byteswap()
    with path.open("xb") as f, wave.open(f, "wb") as wav:
        wav.setnchannels(channels)
        wav.setsampwidth(2)
        wav.setframerate(rate)
        wav.writeframes(codes.tobytes())


def signed(value, channel):
    return value if channel == 0 else -value


def shifted(samples, channels, amount):
    # array('h') rejects integer overflow; never clamp.
    return array("h", (v + signed(amount, i % channels) for i, v in enumerate(samples)))


def prepare(source, output, provenance):
    if not provenance.strip():
        raise ValueError("explicit source provenance required")
    payload = bounded_bytes(source)
    geometry, samples = decode_pcm(payload)
    if max(abs(x) for x in samples) > 32000:
        raise ValueError("insufficient fixed digital headroom; choose another predeclared tap")
    # Freeze all input identities before constructing or evaluating a candidate.
    output.mkdir(parents=True, exist_ok=False)
    reference = output / "reference.wav"
    with reference.open("xb") as f:
        f.write(payload)
    files = {"reference": digest(payload)}
    for label, amount in (("biased", 32), ("zero", 0)):
        path = output / (label + ".wav")
        write_pcm(path, geometry, shifted(samples, geometry[1], amount))
        files[label] = digest(bounded_bytes(path))
    manifest = {"schema": "O2-P1-OFFLINE-DIGITAL-1", "provenance": provenance,
                "reference_is_dc_free_certified": False,
                "geometry": list(geometry), "files": files,
                "cases": case_manifest()}
    payload = (json.dumps(manifest, sort_keys=True, indent=2) + "\n").encode()
    with (output / "manifest.json").open("xb") as f:
        f.write(payload)
    return hashlib.sha256(payload).hexdigest()


def case_manifest():
    return [{"case": label, "raw": raw, "left_offset_pcm16": offset,
             "right_offset_pcm16": -offset, "evidence_available": evidence,
             "common_gain": 0.5} for label, raw, offset, evidence, _ in CASES]


def open_frozen(bundle, expected_sha):
    path = bundle / "manifest.json"
    payload = bounded_bytes(path)
    if digest(payload) != expected_sha:
        raise ValueError("manifest hash differs from pre-candidate freeze")
    manifest = json.loads(payload)
    if (manifest["schema"] != "O2-P1-OFFLINE-DIGITAL-1" or
            manifest["reference_is_dc_free_certified"] is not False or
            manifest["cases"] != case_manifest()):
        raise ValueError("unexpected frozen protocol")
    data = {}
    geometry = tuple(manifest["geometry"])
    for label in ("reference", "biased", "zero"):
        wav = bundle / (label + ".wav")
        payload = bounded_bytes(wav)
        if digest(payload) != manifest["files"][label]:
            raise ValueError("frozen WAV hash mismatch: " + label)
        actual, samples = decode_pcm(payload)
        if actual != geometry:
            raise ValueError("frozen geometry mismatch")
        data[label] = samples
    if (data["biased"] != shifted(data["reference"], geometry[1], 32) or
            data["zero"] != data["reference"]):
        raise ValueError("frozen independent digital operation mismatch")
    return geometry, data, manifest["files"]


def bits(code):
    return struct.pack(">d", code / 32768.0).hex()


def audit(bundle, expected_sha, candidate_dir, native):
    geometry, data, frozen_digests = open_frozen(bundle, expected_sha)
    _, channels, frames = geometry
    results = []
    for label, raw_label, offset, evidence, expected in CASES:
        path = candidate_dir / (label + ".wav")
        payload = bounded_bytes(path)
        actual, candidate = decode_pcm(payload)
        if actual != geometry:
            raise ValueError("candidate geometry mismatch: " + label)
        raw = data[raw_label]
        rows = []
        wanted = []
        for c in range(channels):
            known = signed(32 if raw_label == "biased" else 0, c)
            proposed = signed(offset, c)
            tag = f"{label}_{c}"
            rows.append(f"{tag} {int(evidence)} {bits(known)} {bits(known)} "
                        f"{bits(16384)} {bits(proposed)} {frames}")
            rows.extend(f"{bits(raw[i])} {bits(candidate[i])}" for i in range(c, len(raw), channels))
            wanted.append((tag, *expected, 1, 1, frames if offset else 0))
        result = subprocess.run([str(native.resolve())], input="\n".join(rows) + "\n",
                                text=True, capture_output=True, check=True, timeout=180)
        observed = [tuple([fields[0]] + [int(v) for v in fields[1:]])
                    for line in result.stdout.splitlines() if (fields := line.split())]
        if observed != wanted:
            raise ValueError(f"{label}: native policy or exact correction law mismatch: {observed}")
        results.append({"case": label, "raw_sha256": frozen_digests[raw_label],
                        "candidate_sha256": digest(payload), "native_rows": observed})
    return {"scope": "NUMERICAL_ONLY", "manifest_sha256": expected_sha,
            "channels": channels, "frames": frames, "cases": results,
            "physical_or_perceptual_qualification": False,
            "production_authority": False}


def selftest(native):
    # No actual music in this fixture: varied integer PCM, native mono/stereo.
    checks = 0
    with tempfile.TemporaryDirectory() as work:
        root = Path(work)
        for rate in RATES:
            for channels in (1, 2):
                run = root / f"{rate}-{channels}"
                run.mkdir()
                n = 4099
                geo = rate, channels, n
                source = run / "input.wav"
                samples = array("h", (((i * 17 + (i // 37) * 61) % 16001) - 8000
                                      for i in range(n * channels)))
                write_pcm(source, geo, samples)
                bundle, candidates = run / "frozen", run / "candidates"
                frozen = prepare(source, bundle, "synthetic integer fixture, not music")
                _, data, _ = open_frozen(bundle, frozen)
                candidates.mkdir()
                for label, raw, offset, _, _ in CASES:
                    write_pcm(candidates / (label + ".wav"), geo,
                              shifted(data[raw], channels, -offset))
                report = audit(bundle, frozen, candidates, native)
                checks += sum(len(case["native_rows"]) for case in report["cases"])
                # Same geometry and a plausible PCM file do not suffice:
                # alter one represented sample of the correct candidate.
                target = candidates / "correct.wav"
                original = target.read_bytes()
                geo2, changed = decode_pcm(original)
                changed[0] += 1
                target.unlink()
                write_pcm(target, geo2, changed)
                try:
                    audit(bundle, frozen, candidates, native)
                except ValueError:
                    checks += 1
                else:
                    raise AssertionError("altered candidate accepted")
                finally:
                    target.write_bytes(original)
                # Tampering must be refused before native evaluation.
                for path in (bundle / "manifest.json", bundle / "biased.wav"):
                    original = path.read_bytes()
                    path.write_bytes(original + b"x")
                    try:
                        open_frozen(bundle, frozen)
                    except ValueError:
                        checks += 1
                    else:
                        raise AssertionError("tampered freeze accepted")
                    finally:
                        path.write_bytes(original)
    print(f"AH_O2_P1_OFFLINE_PROTOCOL_PASS checks={checks}")


def materialize_product(bundle, expected_sha, output, project):
    """Run the actual isolated ProjectSession test owner, never the app."""
    geometry, data, frozen_digests = open_frozen(bundle, expected_sha)
    rate, channels, frames = geometry
    if output.exists():
        raise ValueError("candidate output already exists")
    # Keep the owner input private and byte-bound to the independent freeze.
    with tempfile.TemporaryDirectory() as work:
        root = Path(work)
        inputs = root / "input"
        inputs.mkdir()
        for label in ("reference", "biased", "zero"):
            payload = bounded_bytes(bundle / (label + ".wav"))
            if digest(payload) != frozen_digests[label]:
                raise ValueError("frozen input changed before native owner")
            (inputs / (label + ".wav")).write_bytes(payload)
        staging = root / "candidates"
        staging.mkdir()
        report = root / "project.txt"
        env = dict(os.environ, RGSML_O2_OFFLINE_INPUT=str(inputs),
                   RGSML_O2_OFFLINE_OUTPUT=str(staging),
                   RGSML_O2_OFFLINE_RATE=str(rate),
                   RGSML_O2_OFFLINE_CHANNELS=str(channels),
                   RGSML_O2_OFFLINE_FRAMES=str(frames))
        rows = [f"rpDcO2P1FullTapPrivateQualification:offline-{i}" for i in range(len(CASES))]
        result = subprocess.run([str(project.resolve()), *rows, "-o", f"{report},txt"],
                                env=env, timeout=600, capture_output=True, text=True)
        log = report.read_text(encoding="utf-8", errors="replace") if report.exists() else ""
        if result.returncode or any(
                f"rpDcO2P1FullTapPrivateQualification(offline-{i})" not in line
                for i in range(len(CASES))
                for line in [next((line for line in log.splitlines()
                                   if line.startswith("PASS") and
                                   f"rpDcO2P1FullTapPrivateQualification(offline-{i})" in line), "")]):
            raise ValueError("native Project qualification failed:\n" + log[-12000:] +
                             result.stderr[-4000:])
        if {p.name for p in staging.iterdir()} != {label + ".wav" for label, *_ in CASES}:
            raise ValueError("missing or unexpected Product output")
        verified = {}
        for label, raw, offset, _, _ in CASES:
            payload = bounded_bytes(staging / (label + ".wav"))
            actual, samples = decode_pcm(payload)
            if actual != geometry or samples != shifted(data[raw], channels, -offset):
                raise ValueError("native Product candidate differs from independent integer oracle: " + label)
            verified[label] = payload
        # Reject mutation of inputs or freeze before making output available.
        open_frozen(bundle, expected_sha)
        for label in frozen_digests:
            if digest(bounded_bytes(inputs / (label + ".wav"))) != frozen_digests[label]:
                raise ValueError("native owner input changed")
        output.mkdir(parents=True, exist_ok=False)
        for label, payload in verified.items():
            (output / (label + ".wav")).write_bytes(payload)
        (output / "project.txt").write_text(log, encoding="utf-8")
        return {"scope": "PRIVATE_NATIVE_PROJECT_QUALIFICATION_ONLY",
                "manifest_sha256": expected_sha, "geometry": list(geometry),
                "candidates": {label: digest(payload) for label, payload in verified.items()},
                "production_authority": False}


def selftest_product(project):
    checks = 0
    with tempfile.TemporaryDirectory() as work:
        root = Path(work)
        for rate, channels in ((44100, 1), (48000, 2)):
            run = root / f"{rate}-{channels}"
            run.mkdir()
            geo = rate, channels, 4099
            source = run / "input.wav"
            samples = array("h", (((i * 17 + (i // 37) * 61) % 16001) - 8000
                                  for i in range(geo[2] * channels)))
            write_pcm(source, geo, samples)
            frozen = prepare(source, run / "frozen", "synthetic integer fixture, not music")
            report = materialize_product(run / "frozen", frozen, run / "candidates", project)
            checks += len(report["candidates"])
    print(f"AH_O2_P1_NATIVE_PROJECT_PROTOCOL_PASS cases={checks}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)
    p = sub.add_parser("prepare")
    p.add_argument("--source", type=Path, required=True)
    p.add_argument("--output", type=Path, required=True)
    p.add_argument("--provenance", required=True)
    a = sub.add_parser("audit")
    a.add_argument("--bundle", type=Path, required=True)
    a.add_argument("--manifest-sha256", required=True)
    a.add_argument("--candidate-dir", type=Path, required=True)
    a.add_argument("--native", type=Path, required=True)
    s = sub.add_parser("selftest")
    s.add_argument("--native", type=Path, required=True)
    m = sub.add_parser("materialize")
    m.add_argument("--bundle", type=Path, required=True)
    m.add_argument("--manifest-sha256", required=True)
    m.add_argument("--output", type=Path, required=True)
    m.add_argument("--project", type=Path, required=True)
    t = sub.add_parser("selftest-product")
    t.add_argument("--project", type=Path, required=True)
    args = parser.parse_args()
    if args.command == "prepare":
        print(prepare(args.source, args.output, args.provenance))
    elif args.command == "audit":
        print(json.dumps(audit(args.bundle, args.manifest_sha256, args.candidate_dir, args.native), indent=2))
    elif args.command == "materialize":
        print(json.dumps(materialize_product(args.bundle, args.manifest_sha256, args.output, args.project), indent=2))
    elif args.command == "selftest-product":
        selftest_product(args.project)
    else:
        selftest(args.native)


if __name__ == "__main__":
    main()
