import json
import tempfile
import unittest
from pathlib import Path

from l3_music_replay_provenance import EXPECTED, sha256_file
from l3_native_music_rate_evidence import verify_report
from l3_native_music_rate_matrix import ADDITIONAL_RATES, ARMS, reconcile
from l3_native_music_rate_fixture import RATES
from test_l3_native_music_rate_evidence import report

COMMIT = "b" * 40
RUN = 123
ATTEMPT = 1


def write_json(path, value):
    path.write_text(json.dumps(value), encoding="utf-8")


class MatrixTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        for rate in ADDITIONAL_RATES:
            for arm in ARMS:
                directory = self.directory(rate, arm)
                directory.mkdir()
                fixture = {"schema": "rgsml.native-music-rate-fixture/1", "target_rate": rate,
                           "converter_sha256": "c" * 64, "roles": {}}
                for role, pin in EXPECTED.items():
                    fixture["roles"][role] = {
                        "original_sha256": pin, "derived_sha256": ("d" if role == "prepared" else "e") * 64,
                        "original_geometry": {"rate": 44100, "channels": 2, "frames": 44100},
                        "derived_geometry": {"rate": rate, "channels": 2, "frames": rate,
                                             "bits": 24, "format": "pcm"}}
                write_json(directory / "fixture.json", fixture)
                (directory / "converter-probe.txt").write_text("\n".join(
                    f"NATIVE_SRC_PROBE_PASS Fs={r} channels=2 frames={r}" for r in RATES), encoding="utf-8")
                text = report(rate, rate, arm == "protected-p2")
                (directory / "replay.txt").write_text(text, encoding="utf-8")
                record = verify_report(text, rate, rate, arm == "protected-p2")
                record.update(schema="rgsml.native-music-rate-evidence/1", commit=COMMIT,
                              run_id=RUN, run_attempt=ATTEMPT, executable_sha256="e" * 64,
                              fixture_manifest_sha256=sha256_file(directory / "fixture.json"),
                              report_sha256=sha256_file(directory / "replay.txt"))
                write_json(directory / "qualification.json", record)

    def directory(self, rate, arm):
        return self.root / f"native-music-{rate}-{arm}-{RUN}-{ATTEMPT}"

    def test_complete_matrix(self):
        result = reconcile(self.root, COMMIT, RUN, ATTEMPT)
        self.assertEqual(len(result["rows"]), 10)
        self.assertEqual(result["status"], "complete_derived_matrix")

    def test_missing_arm_and_unexpected_artifact_fail(self):
        directory = self.directory(48000, "ordinary")
        directory.rename(self.root / "wrong")
        with self.assertRaises(ValueError):
            reconcile(self.root, COMMIT, RUN, ATTEMPT)

    def test_stale_commit_fails(self):
        with self.assertRaises(ValueError):
            reconcile(self.root, "a" * 40, RUN, ATTEMPT)

    def test_altered_report_fails(self):
        path = self.directory(48000, "ordinary") / "replay.txt"
        path.write_text("invented", encoding="utf-8")
        with self.assertRaises(ValueError):
            reconcile(self.root, COMMIT, RUN, ATTEMPT)

    def test_different_input_between_arms_fails_even_with_updated_record_hash(self):
        directory = self.directory(48000, "protected-p2")
        path = directory / "fixture.json"
        fixture = json.loads(path.read_text(encoding="utf-8"))
        fixture["roles"]["prepared"]["derived_sha256"] = "f" * 64
        write_json(path, fixture)
        record_path = directory / "qualification.json"
        record = json.loads(record_path.read_text(encoding="utf-8"))
        record["fixture_manifest_sha256"] = sha256_file(path)
        write_json(record_path, record)
        with self.assertRaisesRegex(ValueError, "different derived audio"):
            reconcile(self.root, COMMIT, RUN, ATTEMPT)

    def test_missing_converter_probe_rejected(self):
        path = self.directory(48000, "ordinary") / "converter-probe.txt"
        path.write_text("NATIVE_SRC_PROBE_PASS Fs=48000 channels=2 frames=48000", encoding="utf-8")
        with self.assertRaisesRegex(ValueError, "converter probe"):
            reconcile(self.root, COMMIT, RUN, ATTEMPT)

    def test_converter_identity_mismatch_rejected(self):
        directory = self.directory(48000, "protected-p2")
        path = directory / "fixture.json"
        fixture = json.loads(path.read_text(encoding="utf-8"))
        fixture["converter_sha256"] = "a" * 64
        write_json(path, fixture)
        record_path = directory / "qualification.json"
        record = json.loads(record_path.read_text(encoding="utf-8"))
        record["fixture_manifest_sha256"] = sha256_file(path)
        write_json(record_path, record)
        with self.assertRaisesRegex(ValueError, "converter binary changed"):
            reconcile(self.root, COMMIT, RUN, ATTEMPT)

    def test_forged_pcm_digest_rejected(self):
        path = self.directory(48000, "ordinary") / "qualification.json"
        record = json.loads(path.read_text(encoding="utf-8"))
        record["processed_pcm_sha256"] = "f" * 64
        write_json(path, record)
        with self.assertRaises(ValueError):
            reconcile(self.root, COMMIT, RUN, ATTEMPT)


if __name__ == "__main__":
    unittest.main()
