import copy
import json
from pathlib import Path
import unittest
import tempfile

from l3_engine_ab_collect import balanced_order, summarize, tree_digest, parse_host_summaries, execution_witness


class MatchedCollectionTest(unittest.TestCase):
    def setUp(self):
        path = Path(__file__).resolve().parents[2] / "docs/architecture/evidence/ci180-mixed-ordinary-endpoints.json"
        baseline = json.loads(path.read_text(encoding="utf-8-sig"))
        self.order = balanced_order(2)
        self.samples = []
        for i, arm in enumerate(self.order):
            evidence = copy.deepcopy(baseline)
            if arm == "B":
                evidence["provenance"]["commit"] = "b" * 40
            self.samples.append(dict(arm=arm, wall_ms=1000+i, exit_code=0, timed_out=False,
                                     memory_samples=1, observed_peak_working_set_bytes=1024,
                                     execution_witness=dict(mode="serial", witnessed=True), evidence=evidence))

    def test_counterbalanced_order(self):
        self.assertEqual(self.order, ["A", "B", "B", "A"])
        self.assertEqual(balanced_order(4), ["A", "B", "B", "A", "B", "A", "A", "B"])
        for n in (0, 1, 3):
            with self.assertRaises(ValueError):
                balanced_order(n)

    def test_fir_fingerprint_is_content_and_path_bound(self):
        with tempfile.TemporaryDirectory() as left, tempfile.TemporaryDirectory() as right:
            a, b = Path(left), Path(right)
            (a / "coeff.bin").write_bytes(b"same")
            (b / "coeff.bin").write_bytes(b"same")
            self.assertEqual(tree_digest(a), tree_digest(b))
            (b / "coeff.bin").write_bytes(b"changed")
            self.assertNotEqual(tree_digest(a), tree_digest(b))
            (b / "coeff.bin").unlink()
            with self.assertRaises(ValueError):
                tree_digest(b)

    def test_host_accounting_and_missing_old_telemetry(self):
        line = ("QINFO: AutoMatch host summary: engine=V1 terminal=verified_candidate "
                "cap=10 reserve=1 evaluations=8 receipts=3 fresh=1 parallel=0")
        sample, = parse_host_summaries(line)
        self.assertEqual(sample["evaluations"], 8)
        self.assertEqual(sample["terminal"], "verified_candidate")
        self.assertFalse(sample["parallel_requested"])
        self.assertEqual(parse_host_summaries("historical report"), [])
        for bad in (line.replace("evaluations=8", "evaluations=10"),
                    line.replace("fresh=1", "fresh=0"),
                    line.replace("receipts=3", "receipts=9"),
                    line.replace("cap=10", "cap=unknown")):
            with self.assertRaises(ValueError):
                parse_host_summaries(bad)

    def test_parallel_fallback_is_not_parallel_evidence(self):
        actual = "AM-PAR launch requested: yes; seed execution: companion used"
        fallback = "AM-PAR launch requested: yes; seed execution: serial only"
        serial = "AM-PAR launch requested: no; seed execution: serial only"
        self.assertTrue(execution_witness(actual, "parallel")["witnessed"])
        self.assertFalse(execution_witness(fallback, "parallel")["witnessed"])
        self.assertFalse(execution_witness(serial, "parallel")["witnessed"])
        self.assertTrue(execution_witness(serial, "serial")["witnessed"])
        self.assertFalse(execution_witness(actual, "serial")["witnessed"])
        self.assertFalse(execution_witness("", "parallel")["witnessed"])
        self.samples[1]["execution_witness"] = execution_witness(fallback, "parallel")
        self.assertFalse(summarize(self.samples, self.order)["complete_usable_collection"])

    def test_complete_collection_is_not_performance_qualification(self):
        result = summarize(self.samples, self.order)
        self.assertTrue(result["complete_usable_collection"])
        self.assertTrue(result["functional_witness_exact"])
        self.assertFalse(result["performance_qualified"])
        self.assertFalse(result["evaluation_cap_verified"])
        self.assertFalse(result["graph_receipt_parity_qualified"])
        self.assertEqual(result["arms"]["A"]["runs"], 2)

    def test_functional_regression_is_visible(self):
        self.samples[1]["evidence"]["actions"][0]["scores"]["dynamics"] = -123.0
        self.assertFalse(summarize(self.samples, self.order)["functional_witness_exact"])

    def test_failed_or_unmeasured_sample_cannot_be_discarded(self):
        self.samples[1]["timed_out"] = True
        result = summarize(self.samples, self.order)
        self.assertFalse(result["complete_usable_collection"])
        self.assertIsNone(result["functional_witness_exact"])
        self.assertEqual(result["arms"]["B"]["runs"], 2)
        self.samples[1]["timed_out"] = False
        self.samples[1]["memory_samples"] = 0
        self.assertFalse(summarize(self.samples, self.order)["complete_usable_collection"])
        with self.assertRaises(ValueError):
            summarize(self.samples[:-1], self.order)


if __name__ == "__main__":
    unittest.main()
