import hashlib
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from l3_music_replay_provenance import EXPECTED, manifest, sha256_file


class ProvenanceTests(unittest.TestCase):
    def test_hash_streams_real_bytes(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "fixture"
            data = b"fixture" * 200000
            path.write_bytes(data)
            self.assertEqual(sha256_file(path), hashlib.sha256(data).hexdigest())

    @patch("l3_music_replay_provenance.sha256_file")
    def test_exact_identity(self, hash_file):
        hash_file.side_effect = [EXPECTED["prepared"], EXPECTED["reference"], "e"*64]
        result = manifest("c"*40, "exe", "p", "r", "quality", "102", "1")
        self.assertEqual(result["wav_sha256"], EXPECTED)
        self.assertEqual(result["executable_sha256"], "e"*64)
        self.assertEqual(result["run_id"], 102)

    @patch("l3_music_replay_provenance.sha256_file")
    def test_mixed_ordinary_profile_retains_exact_provenance(self, hash_file):
        hash_file.side_effect = [EXPECTED["prepared"], EXPECTED["reference"], "e"*64]
        result = manifest("c"*40, "exe", "p", "r", "mixed-ordinary-endpoints", "102", "1")
        self.assertEqual(result["profile"], "mixed-ordinary-endpoints")
        self.assertEqual(result["wav_sha256"], EXPECTED)
        self.assertEqual(result["executable_sha256"], "e"*64)

    @patch("l3_music_replay_provenance.sha256_file")
    def test_wrong_wav_identity_fails(self, hash_file):
        hash_file.side_effect = ["0"*64, EXPECTED["reference"]]
        with self.assertRaises(ValueError):
            manifest("c"*40, "exe", "p", "r", "quality", "102", "1")

    def test_invalid_commit_fails_before_read(self):
        with self.assertRaises(ValueError):
            manifest("unknown", "exe", "p", "r", "quality", "102", "1")


if __name__ == "__main__":
    unittest.main()
