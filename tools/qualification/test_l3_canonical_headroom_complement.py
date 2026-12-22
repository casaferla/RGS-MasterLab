import unittest
from compare_l3_canonical_headroom_complement import compare
from test_l3_canonical_seed_parity import arm, complement_arm
from test_l3_canonical_gain_recovery import MANIFEST as BASE_MANIFEST


MANIFEST = dict(BASE_MANIFEST, profile="canonical-headroom-complement")


def decorate(text, headroom=False):
    text = text.replace("standalone_role_coverage=0",
        "standalone_role_coverage=0 fixed_headroom_gain_hypotheses="+str(int(headroom)))
    if headroom:
        text = text.replace(
            "seed index=1 disposition=0 tonal=1 spectral=0 comp=0 transient=0 side=0 stereo=0 loudness=0 gain_destination=0 gain_fraction=1",
            "seed index=1 disposition=0 tonal=0 spectral=0 comp=0 transient=0 side=0 stereo=0 loudness=1 gain_destination=0 gain_fraction=0.475")
    return text+"\nCanonical music gain context fixed_peak=0.7943282347242815 residual_db=4 prior_gain_db=0"


def baseline():
    return decorate(arm())


def headroom():
    return decorate(arm().replace("phase=seed index=2 domain=0 loss=1 raw_pct=2",
        "phase=seed index=2 domain=0 loss=1 raw_pct=3"), True)


class ConditionalComplementTests(unittest.TestCase):
    def test_equal_budget_conditional_measurement(self):
        value = compare(baseline(), headroom(), decorate(complement_arm(), True), MANIFEST)
        self.assertEqual(value["status"], "measured-comparison")
        self.assertEqual(value["headroom_vs_baseline"]["status"], "measured-comparison")
        self.assertFalse(value["nonregressing_complement_improvement"])
        self.assertFalse(value["authorizes_product_apply"])

    def test_no_proposal_remains_inconclusive(self):
        combined = headroom().replace("fresh_cap=1", "fresh_cap=1 complement_cap=2")
        value = compare(baseline(), headroom(), combined, MANIFEST)
        self.assertEqual(value["status"], "inconclusive-no-complement-proposed")
        self.assertIsNone(value["nonregressing_complement_improvement"])

    def test_changed_seed_screen_cannot_establish_conditional_effect(self):
        combined = decorate(complement_arm(), True).replace("phase=seed index=2 domain=0 loss=1 raw_pct=3",
            "phase=seed index=2 domain=0 loss=1 raw_pct=4")
        with self.assertRaises(ValueError):
            compare(baseline(), headroom(), combined, MANIFEST)

    def test_wrong_profile_rejected(self):
        with self.assertRaises(ValueError):
            compare(baseline(), headroom(), decorate(complement_arm(), True), BASE_MANIFEST)


if __name__ == "__main__":
    unittest.main()
