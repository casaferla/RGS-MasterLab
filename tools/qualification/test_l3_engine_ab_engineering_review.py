import copy
import unittest

from l3_engine_ab_engineering_review import review


class EngineeringReviewTest(unittest.TestCase):
    def setUp(self):
        order = ["A", "B", "B", "A"]
        self.record = dict(mode="parallel", order=order,
                           summary=dict(complete_usable_collection=True, functional_witness_exact=True),
                           samples=[dict(arm=arm, exit_code=0, timed_out=False,
                                         execution_witness=dict(mode="parallel", witnessed=True),
                                         wall_ms=1000 if arm == "A" else 1040,
                                         observed_peak_working_set_bytes=1000 if arm == "A" else 1090)
                                    for arm in order])

    def test_bounds_and_nonqualification(self):
        result = review(self.record)
        self.assertTrue(result["within_provisional_bounds"])
        self.assertAlmostEqual(result["wall_overhead_percent"], 4.0)
        self.assertAlmostEqual(result["working_set_overhead_percent"], 9.0)
        self.assertFalse(result["statistical_qualification"])
        self.assertFalse(result["release_qualified"])
        self.assertFalse(result["graph_receipt_parity_qualified"])
        self.record["samples"][1]["wall_ms"] = 1200
        self.assertFalse(review(self.record)["within_provisional_bounds"])

    def test_missing_or_wrong_mode_not_accepted(self):
        for mutation in ("wrong_mode", "timeout", "missing", "no_parity"):
            with self.subTest(mutation=mutation):
                bad = copy.deepcopy(self.record)
                if mutation == "wrong_mode":
                    bad["samples"][0]["execution_witness"]["mode"] = "serial"
                elif mutation == "timeout":
                    bad["samples"][0]["timed_out"] = True
                elif mutation == "missing":
                    bad["samples"][0]["wall_ms"] = None
                else:
                    bad["summary"]["functional_witness_exact"] = False
                with self.assertRaises(ValueError):
                    review(bad)


if __name__ == "__main__":
    unittest.main()
