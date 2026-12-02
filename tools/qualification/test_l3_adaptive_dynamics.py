import unittest
from compare_l3_adaptive_dynamics import compare
from test_l3_canonical_tonal_refit import variant
from test_l3_canonical_seed_parity import graph
from test_l3_canonical_gain_recovery import MANIFEST as BASE_MANIFEST

MANIFEST = dict(BASE_MANIFEST, profile="canonical-adaptive-dynamics")


def arm(adaptive=False):
    report = variant().replace("global=0.8 tonal=0.9 dynamics=0.85 stereo=0.95 loudness=0.9",
                               "global=1 tonal=1 dynamics=1 stereo=1 loudness=1")
    report = report.replace("standalone_role_coverage=0", f"standalone_role_coverage=0 adaptive_dynamics={int(adaptive)}")
    report = report.replace("index=2 disposition=0 tonal=0 spectral=1 comp=0 transient=0",
                            "index=2 disposition=0 tonal=0 spectral=1 comp=0 transient=3")
    report += f"\nCanonical music adaptive dynamics available={int(adaptive)}"
    report += "\nCanonical music corrective tonal=1 dynamics=1 stereo=1 loudness=1"
    if adaptive:
        report = report.replace(f"seed graph index=2 sha256={graph(3)}", f"seed graph index=2 sha256={graph(80)}")
        report = report.replace(f"params_sha256={graph(214)}", f"params_sha256={graph(800)}")
    return report


class AdaptiveDynamicsTests(unittest.TestCase):
    def test_matched_physical_control_and_measured_pair(self):
        value = compare(arm(), arm(True), MANIFEST)
        self.assertEqual(value["status"], "measured-comparison")
        self.assertEqual(value["unchanged_control_graphs"], 7)
        self.assertEqual(value["adaptive_pair_trials"][0]["index"], 2)
        self.assertFalse(value["authorizes_product_apply"])

    def test_native_mask_and_measured_pool_are_required_for_policy_comparison(self):
        value = compare(arm(), arm(True), MANIFEST)
        self.assertEqual(value["control_selection"]["status"], "measured-comparison")
        self.assertEqual(value["control_selection"]["compared_candidate_count"], 13)
        self.assertEqual(value["adaptive_selection"]["compared_candidate_count"], 13)
        with self.assertRaises(ValueError):
            compare(arm(), arm(True).replace("corrective tonal=1", "corrective tonal=0"), MANIFEST)
        with self.assertRaises(ValueError):
            compare(arm(), arm(True).replace(f"seed graph index=2 sha256={graph(80)}",
                                            f"seed graph index=2 sha256={graph(3)}"), MANIFEST)

    def test_unrelated_dsp_change_is_rejected(self):
        other = arm(True).replace(f"params_sha256={graph(213)}", f"params_sha256={graph(801)}")
        with self.assertRaises(ValueError):
            compare(arm(), other, MANIFEST)

    def test_unequal_budget_or_amount_is_rejected(self):
        for other in (arm(True).replace("total_cap=16", "total_cap=17"),
                      arm(True).replace("global=1 tonal=1", "global=0.8 tonal=1")):
            with self.assertRaises(ValueError):
                compare(arm(), other, MANIFEST)

    def test_missing_pair_is_explicit_negative_result(self):
        a = arm().replace("comp=0 transient=3", "comp=0 transient=0")
        b = a.replace("adaptive_dynamics=0", "adaptive_dynamics=1")
        self.assertEqual(compare(a, b, MANIFEST)["status"], "inconclusive-no-adaptive-pair")


if __name__ == "__main__":
    unittest.main()
