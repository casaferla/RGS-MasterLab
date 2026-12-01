import unittest
from compare_l3_canonical_quality_suite import compare, summarize_tradeoffs
from test_l3_canonical_seed_parity import complement_arm
from test_l3_canonical_idir import variant
from test_l3_canonical_gain_recovery import MANIFEST as BASE_MANIFEST


MANIFEST = dict(BASE_MANIFEST, profile="canonical-quality-suite")
STD = " finer_second_pass=0 gain_coupled_second_pass=0 refine_active_input_gain=0"


def donor(text):
    return text.replace("phase=seed index=2 domain=0 loss=1 raw_pct=2",
                        "phase=seed index=2 domain=0 loss=1 raw_pct=3")


def fixture():
    base = donor(variant())
    recovery = base.replace("bounded_input_gain_hypotheses=0", "bounded_input_gain_hypotheses=1").replace(
        "seed index=1 disposition=0 tonal=1 spectral=0 comp=0 transient=0 side=0 stereo=0 loudness=0 gain_destination=0 gain_fraction=1",
        "seed index=1 disposition=0 tonal=0 spectral=0 comp=0 transient=0 side=0 stereo=0 loudness=1 gain_destination=0 gain_fraction=0.5")
    coverage = base.replace("standalone_role_coverage=0", "standalone_role_coverage=1").replace(
        "seed index=1 disposition=0 tonal=1 spectral=0 comp=0",
        "seed index=1 disposition=0 tonal=0 spectral=0 comp=1")
    return base, dict(recovery=recovery, coverage=coverage,
        complement=complement_arm().replace("standalone_role_coverage=0", "standalone_role_coverage=0"+STD),
        fine=donor(variant("fine", True)), coupled=donor(variant("coupled", True)))


class SuiteTests(unittest.TestCase):
    def test_all_arms_against_shared_baseline(self):
        base, arms = fixture()
        result = compare(base, arms, MANIFEST)
        self.assertEqual(result["status"], "diagnostic-suite-complete")
        self.assertEqual(len(result["measured_arms"]), 5)
        self.assertFalse(result["authorizes_product_apply"])

    def test_inconclusive_is_not_a_positive_quality_claim(self):
        base, arms = fixture()
        arms["coupled"] = donor(variant("coupled"))
        result = compare(base, arms, MANIFEST)
        self.assertEqual(result["status"], "diagnostic-suite-complete")
        self.assertNotIn("coupled", result["measured_arms"])
        self.assertNotIn("achieved_delta_pp", result["outcomes"]["coupled"])

    def test_incompatible_arm_is_not_a_completed_suite(self):
        base, arms = fixture()
        arms["fine"] = arms["fine"].replace("total_cap=16", "total_cap=17")
        result = compare(base, arms, MANIFEST)
        self.assertEqual(result["status"], "incompatible-experiment")
        self.assertEqual(result["incompatible_arms"], ["fine"])

    def test_tradeoffs_do_not_equate_total_gain_with_all_domains_gain(self):
        def measured(t,d,s,l):
            return dict(status="measured-comparison", balanced_target_delta=-1,
                achieved_delta_pp=dict(Tonal=t,Dynamics=d,Stereo=s,Loudness=l,Total=(t+d+s+l)/4))
        value = summarize_tradeoffs(dict(
            gain=measured(0,-1,0,10), tonal=measured(3,0,0,0),
            dominated=measured(2,0,0,0),
            incomplete=dict(status="measured-comparison", achieved_delta_pp=dict(Tonal=9))))
        self.assertEqual(value["domain_frontier"], ["gain","tonal"])
        self.assertEqual(value["nonregressing_improvements"], ["tonal","dominated"])
        self.assertFalse(value["authorizes_product_apply"])

    def test_missing_arm_rejected(self):
        base, arms = fixture()
        del arms["fine"]
        with self.assertRaises(ValueError):
            compare(base, arms, MANIFEST)


if __name__ == "__main__":
    unittest.main()
