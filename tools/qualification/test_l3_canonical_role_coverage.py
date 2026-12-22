import unittest
from compare_l3_canonical_role_coverage import compare
from test_l3_canonical_gain_recovery import arm, MANIFEST


PROVENANCE = dict(MANIFEST, profile="canonical-coverage")


def coverage(ready=True):
    return arm(ready=ready).replace("standalone_role_coverage=0", "standalone_role_coverage=1").replace(
        "seed index=1 disposition=0 tonal=1 spectral=0 comp=0",
        "seed index=1 disposition=0 tonal=0 spectral=0 comp=1")


class CoverageTests(unittest.TestCase):
    def test_more_individual_roles_is_not_a_quality_claim(self):
        value = compare(arm(), coverage(), PROVENANCE)
        self.assertEqual(value["status"], "measured-comparison")
        self.assertEqual(value["gained_standalone_roles"], ["comp"])
        self.assertEqual(value["achieved_delta_pp"]["Total"], 0)
        self.assertFalse(value["authorizes_product_apply"])

    def test_negative_candidate_has_no_achieved_delta(self):
        value = compare(arm(), coverage(False), PROVENANCE)
        self.assertNotIn("achieved_delta_pp", value)

    def test_equal_budget_and_fixed_are_required(self):
        other = coverage().replace("total_cap=16", "total_cap=17")
        self.assertEqual(compare(arm(), other, PROVENANCE)["status"], "incomparable-fixed-or-budget")

    def test_gain_policy_and_lane_mode_are_not_changed(self):
        with self.assertRaises(ValueError):
            compare(arm(), coverage().replace("bounded_input_gain_hypotheses=0",
                                               "bounded_input_gain_hypotheses=1"), PROVENANCE)
        with self.assertRaises(ValueError):
            compare(arm(), coverage().replace("requested_seed_lanes=1", "requested_seed_lanes=2"), PROVENANCE)


if __name__ == "__main__":
    unittest.main()
