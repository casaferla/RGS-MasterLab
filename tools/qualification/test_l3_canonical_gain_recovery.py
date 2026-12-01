import unittest
from compare_l3_canonical_gain_recovery import compare
from l3_music_replay_provenance import EXPECTED
from test_l3_canonical_quality_report import report


MANIFEST = dict(schema="rgsml.music-replay-provenance/1", wav_sha256=EXPECTED,
                profile="canonical-recovery", commit="c"*40,
                executable_sha256="e"*64, run_id=104, run_attempt=1)


def arm(recovery=False, ready=True):
    text = report(ready) + (
        "\nCanonical music concurrency requested_seed_lanes=1 dependent_idir_lanes=1"
        "\nCanonical music concurrency outcome parallel_requested=0 companion_completed=0 serial_fallbacks=0")
    if recovery:
        text = text.replace("bounded_input_gain_hypotheses=0", "bounded_input_gain_hypotheses=1")
        text = text.replace("seed index=1 disposition=0 tonal=1 spectral=0 comp=0 transient=0 side=0 stereo=0 loudness=0 gain_destination=0 gain_fraction=1",
                            "seed index=1 disposition=0 tonal=0 spectral=0 comp=0 transient=0 side=0 stereo=0 loudness=1 gain_destination=0 gain_fraction=0.5")
    return text


class GainRecoveryTests(unittest.TestCase):
    def test_equal_budget_measured_experiment_is_not_apply(self):
        value = compare(arm(), arm(True), MANIFEST)
        self.assertEqual(value["status"], "measured-comparison")
        self.assertEqual(value["achieved_delta_pp"]["Total"], 0)
        self.assertEqual(value["fractional_trials"][0]["gain_fraction"], .5)
        self.assertFalse(value["authorizes_product_apply"])

    def test_no_candidate_is_not_fabricated_quality(self):
        value = compare(arm(), arm(True, False), MANIFEST)
        self.assertEqual(value["status"], "measured-comparison")
        self.assertNotIn("achieved_delta_pp", value)

    def test_other_policy_must_be_identical(self):
        other = arm(True).replace("standalone_role_coverage=0", "standalone_role_coverage=1")
        self.assertEqual(compare(arm(), other, MANIFEST)["status"], "incomparable-fixed-or-budget")

    def test_wrong_fixed_is_incomparable(self):
        other = arm(True).replace("role=fixed sha256="+"a"*64, "role=fixed sha256="+"b"*64)
        self.assertEqual(compare(arm(), other, MANIFEST)["status"], "incomparable-fixed-or-budget")

    def test_no_fractional_work_is_inconclusive(self):
        other = arm().replace("bounded_input_gain_hypotheses=0", "bounded_input_gain_hypotheses=1")
        self.assertEqual(compare(arm(), other, MANIFEST)["status"], "inconclusive-no-fractional-trial")

    def test_policy_and_serial_mode_are_required(self):
        with self.assertRaises(ValueError):
            compare(arm(), arm(), MANIFEST)
        with self.assertRaises(ValueError):
            compare(arm(), arm(True).replace("requested_seed_lanes=1", "requested_seed_lanes=2"), MANIFEST)


if __name__ == "__main__":
    unittest.main()
