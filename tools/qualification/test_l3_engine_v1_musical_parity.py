import copy
import json
import unittest
from pathlib import Path
from l3_engine_v1_musical_parity import compare


class V1ParityTests(unittest.TestCase):
    def setUp(self):
        path = Path(__file__).resolve().parents[2] / "docs/architecture/evidence/ci180-mixed-ordinary-endpoints.json"
        self.baseline = json.loads(path.read_text(encoding="utf-8"))
        self.candidate = copy.deepcopy(self.baseline)
        self.candidate["provenance"]["commit"] = "candidate"

    def test_exact_witness_with_independent_build_and_timing(self):
        self.candidate["provenance"]["executable_sha256"] = "new"
        self.candidate["actions"][0]["graph"]["elapsed_ms"] += 1
        result = compare(self.baseline, self.candidate, "candidate")
        self.assertTrue(result["functional_witness_exact"])
        self.assertTrue(result["graph_cross_run_exact"])

    def test_signed_score_and_pcm_mismatch_are_not_ignored(self):
        self.candidate["actions"][0]["scores"]["dynamics"] = 0
        self.candidate["archive_pcm"] = "different"
        result = compare(self.baseline, self.candidate, "candidate")
        self.assertFalse(result["functional_witness_exact"])
        self.assertEqual(result["mismatches"], ["actions", "archive_pcm"])

    def test_negative_action_is_not_an_apply(self):
        self.candidate["actions"][1]["applied"] = True
        self.assertFalse(compare(self.baseline, self.candidate, "candidate")["functional_witness_exact"])

    def test_unrelated_wave_or_commit_rejected(self):
        with self.assertRaises(ValueError):
            compare(self.baseline, self.candidate, "wrong")
        self.candidate["provenance"]["wav_sha256"]["prepared"] = "wrong"
        with self.assertRaises(ValueError):
            compare(self.baseline, self.candidate, "candidate")

    def test_cross_run_graph_digest_not_yet_a_semantic_gate(self):
        self.candidate["initial"]["graph_sha256"] = "other-id-allocation"
        result = compare(self.baseline, self.candidate, "candidate")
        self.assertTrue(result["functional_witness_exact"])
        self.assertFalse(result["graph_cross_run_exact"])


if __name__ == "__main__":
    unittest.main()
