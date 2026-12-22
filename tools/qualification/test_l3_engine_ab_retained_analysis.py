import tempfile
import unittest
from pathlib import Path

from l3_engine_ab_retained_analysis import analyse
from l3_music_replay_provenance import sha256_file
from test_l3_engine_historical_ledger import JOINT, SEQUENTIAL


class RetainedAnalysisTest(unittest.TestCase):
    def test_hash_bound_reanalysis_and_variability(self):
        with tempfile.TemporaryDirectory() as path:
            root = Path(path)
            order = ["A", "B", "B", "A"]
            samples = []
            for i, arm in enumerate(order, 1):
                report = root / f"{i:02d}-{arm}.txt"
                report.write_text(JOINT + SEQUENTIAL, encoding="utf-8")
                samples.append(dict(arm=arm, wall_ms=1000+i,
                                    observed_peak_working_set_bytes=2048+i,
                                    report_sha256=sha256_file(report)))
            record = dict(order=order, samples=samples, summary=dict(
                complete_usable_collection=True, functional_witness_exact=True))
            result = analyse(record, root)
            self.assertTrue(result["observed_action_ledger_exact"])
            self.assertEqual(result["descriptive_performance"]["A"]["wall_ms_range"],
                             [1001, 1004])
            self.assertFalse(result["performance_qualified"])
            self.assertFalse(result["evaluation_cap_verified"])
            report.write_text("changed", encoding="utf-8")
            with self.assertRaises(ValueError):
                analyse(record, root)


if __name__ == "__main__":
    unittest.main()
