"""Synthetic comparator tests only, not real music evidence."""
import re
import unittest
from compare_l3_canonical_joint_headroom import compare
from test_l3_canonical_headroom import experiment
from test_l3_canonical_gain_recovery import MANIFEST as BASE_MANIFEST


MANIFEST = dict(BASE_MANIFEST, profile="canonical-live-quality")


def baseline():
    return (experiment()
            .replace("fixed_headroom_gain_hypotheses=1",
                     "fixed_headroom_gain_hypotheses=1 joint_headroom_gain_hypothesis=0")
            .replace("seed index=8 disposition=3 tonal=2 spectral=0 comp=0 transient=0 side=0 stereo=0 loudness=0",
                     "seed index=8 disposition=3 tonal=2 spectral=0 comp=0 transient=0 side=0 stereo=0 loudness=1"))


def joint():
    rows = []
    for line in baseline().replace("joint_headroom_gain_hypothesis=0",
                                   "joint_headroom_gain_hypothesis=1").splitlines():
        match = re.search(r"seed index=(\d+) disposition=(\d+)", line)
        if match and int(match.group(1)) >= 2:
            index = int(match.group(1))
            if index == 2:
                rows.append("Canonical music seed index=2 disposition=0 tonal=2 spectral=0 comp=0 transient=0 side=0 stereo=0 loudness=1 gain_destination=0 gain_fraction=0.475")
            line = line.replace(match.group(0),
                f"seed index={index+1} disposition={3 if index>=7 else 0}")
        rows.append(line)
    return "\n".join(rows)


class JointHeadroomTests(unittest.TestCase):
    def test_isolated_joint_measured_comparison(self):
        value = compare(baseline(), joint(), MANIFEST)
        self.assertEqual(value["status"], "measured-comparison")
        self.assertEqual(value["joint_trial"]["family"]["tonal"], 2)
        self.assertFalse(value["authorizes_product_apply"])
        self.assertFalse(value["nonregressing_improvement"])

    def test_wrong_fraction_and_menu_rejected(self):
        for other in (joint().replace("loudness=1 gain_destination=0 gain_fraction=0.475",
                                     "loudness=1 gain_destination=0 gain_fraction=0.6", 1),
                      joint().replace("seed index=9 disposition=3 tonal=2",
                                      "seed index=9 disposition=3 tonal=3")):
            with self.assertRaises(ValueError):
                compare(baseline(), other, MANIFEST)

    def test_no_proposal_inconclusive(self):
        other = baseline().replace("joint_headroom_gain_hypothesis=0",
                                   "joint_headroom_gain_hypothesis=1")
        self.assertEqual(compare(baseline(), other, MANIFEST)["status"],
                         "inconclusive-no-joint-proposal")

    def test_wrong_profile_and_fixed_rejected(self):
        with self.assertRaises(ValueError):
            compare(baseline(), joint(), BASE_MANIFEST)
        with self.assertRaises(ValueError):
            compare(baseline(), joint().replace("fixed_peak=0.7943282347242815",
                                               "fixed_peak=0.9"), MANIFEST)


if __name__ == "__main__":
    unittest.main()
