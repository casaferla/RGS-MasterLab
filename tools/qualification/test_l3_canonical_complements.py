import unittest
from compare_l3_canonical_complements import compare
from test_l3_canonical_seed_parity import arm, complement_arm
from test_l3_canonical_gain_recovery import MANIFEST as BASE_MANIFEST


MANIFEST = dict(BASE_MANIFEST, profile="canonical-complement")


def baseline():
    return arm().replace("phase=seed index=2 domain=0 loss=1 raw_pct=2",
                         "phase=seed index=2 domain=0 loss=1 raw_pct=3")


class ComplementTests(unittest.TestCase):
    def test_equal_budget_comparison_does_not_authorize_apply(self):
        value = compare(baseline(), complement_arm(), MANIFEST)
        self.assertEqual(value["status"], "measured-comparison")
        self.assertEqual(value["achieved_delta_pp"]["Total"], 0)
        self.assertTrue(value["complement_trials"][0]["chosen"])
        self.assertFalse(value["authorizes_product_apply"])

    def test_different_seed_population_is_incomparable(self):
        self.assertEqual(compare(arm(), complement_arm(), MANIFEST)["status"],
                         "incomparable-seed-screen")

    def test_no_proposals_is_explicit(self):
        value = compare(baseline(), baseline().replace("fresh_cap=1", "fresh_cap=1 complement_cap=2"), MANIFEST)
        self.assertEqual(value["status"], "inconclusive-no-complement-proposed")
        self.assertNotIn("achieved_delta_pp", value)

    def test_wrong_budget_is_incomparable(self):
        other = complement_arm().replace("total_cap=16", "total_cap=17")
        self.assertEqual(compare(baseline(), other, MANIFEST)["status"], "incomparable-fixed-or-budget")

    def test_inverted_policy_is_rejected(self):
        with self.assertRaises(ValueError):
            compare(baseline(), baseline(), MANIFEST)


if __name__ == "__main__":
    unittest.main()
