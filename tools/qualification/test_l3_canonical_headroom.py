import unittest
from compare_l3_canonical_headroom import compare, expected_fractions
from test_l3_canonical_gain_recovery import MANIFEST as BASE_MANIFEST, arm


MANIFEST = dict(BASE_MANIFEST, profile="canonical-headroom")


def baseline():
    return arm().replace("standalone_role_coverage=0",
        "standalone_role_coverage=0 fixed_headroom_gain_hypotheses=0")+"\nCanonical music gain context fixed_peak=0.7943282347242815 residual_db=4 prior_gain_db=0"


def experiment():
    return baseline().replace("fixed_headroom_gain_hypotheses=0", "fixed_headroom_gain_hypotheses=1").replace(
        "seed index=1 disposition=0 tonal=1 spectral=0 comp=0 transient=0 side=0 stereo=0 loudness=0 gain_destination=0 gain_fraction=1",
        "seed index=1 disposition=0 tonal=0 spectral=0 comp=0 transient=0 side=0 stereo=0 loudness=1 gain_destination=0 gain_fraction=0.475")


class HeadroomTests(unittest.TestCase):
    def test_equal_budget_and_measured_peak(self):
        value = compare(baseline(), experiment(), MANIFEST)
        self.assertEqual(value["status"], "measured-comparison")
        self.assertAlmostEqual(value["expected_fractions"][0], .475)
        self.assertFalse(value["authorizes_product_apply"])

    def test_wrong_fraction_rejected(self):
        with self.assertRaises(ValueError):
            compare(baseline(), experiment().replace("gain_fraction=0.475","gain_fraction=0.6"), MANIFEST)

    def test_missing_legal_proposal_inconclusive(self):
        value = compare(baseline(), baseline().replace("fixed_headroom_gain_hypotheses=0","fixed_headroom_gain_hypotheses=1"), MANIFEST)
        self.assertEqual(value["status"], "inconclusive-no-headroom-trial")

    def test_measured_context_must_match(self):
        self.assertEqual(compare(baseline(), experiment().replace("fixed_peak=0.7943282347242815","fixed_peak=0.9"), MANIFEST)["status"],
                         "incomparable-fixed-or-budget")

    def test_no_headroom_never_imputes_gain(self):
        self.assertEqual(expected_fractions(dict(fixed_peak=1.0,residual_db=4,prior_gain_db=0),0),[])


if __name__ == "__main__":
    unittest.main()
