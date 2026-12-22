"""Emit explicit identity for the same-WAV music quality benchmark."""
import argparse
import hashlib
import json
import re
from pathlib import Path

EXPECTED = {
    "prepared": "7b7c734f79c76e6e5b5559a54a37f932a898a8a9a3de3259d8ddf02f760b4f8d",
    "reference": "59343c55dec42e08544280af2e019be66d6cf2cb4c6911b17253d1b4f4a9c5f7",
}


def sha256_file(path):
    digest = hashlib.sha256()
    with Path(path).open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def manifest(commit, executable, prepared, reference, profile, run_id, run_attempt):
    if re.fullmatch(r"[a-f0-9]{40}", commit) is None:
        raise ValueError("invalid checkout commit")
    hashes = {"prepared": sha256_file(prepared), "reference": sha256_file(reference)}
    if hashes != EXPECTED:
        raise ValueError("benchmark audio identity mismatch")
    if profile not in ("quality", "legacy-parity", "dynamics-order", "transition", "canonical-parity", "canonical-product-parity", "historical-quality-recovery", "ordinary-topology", "legacy-ordinary-apply", "mixed-ordinary-endpoints", "engine-v2-ab", "canonical-recovery", "canonical-coverage", "canonical-complement", "canonical-idir", "canonical-headroom", "canonical-headroom-complement", "canonical-quality-suite", "canonical-live-owner", "canonical-native-rates", "canonical-live-quality", "canonical-idir-reserved", "canonical-peak-repair", "canonical-live-repair", "canonical-headroom-idir", "canonical-peak-repair-idir", "canonical-tonal-refit", "canonical-adaptive-dynamics", "canonical-tonal-geometry"):
        raise ValueError("invalid profile")
    if int(run_id) <= 0 or int(run_attempt) <= 0:
        raise ValueError("invalid CI run identity")
    return {
        "schema": "rgsml.music-replay-provenance/1",
        "commit": commit,
        "executable_sha256": sha256_file(executable),
        "wav_sha256": hashes,
        "profile": profile,
        "run_id": int(run_id),
        "run_attempt": int(run_attempt),
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("commit", "executable", "prepared", "reference", "profile", "run-id", "run-attempt", "output"):
        parser.add_argument("--" + key, required=True)
    args = parser.parse_args()
    data = manifest(args.commit, args.executable, args.prepared, args.reference, args.profile,
                    args.run_id, args.run_attempt)
    Path(args.output).write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
