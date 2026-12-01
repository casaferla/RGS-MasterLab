"""Synthetic peak repair report contracts; not native music evidence."""
import math
import unittest
from compare_l3_canonical_peak_repair import compare
from test_l3_canonical_seed_parity import arm, graph
from test_l3_canonical_gain_recovery import MANIFEST as BASE_MANIFEST


MANIFEST = dict(BASE_MANIFEST, profile="canonical-peak-repair")


def baseline():
    return arm().replace("phase=seed index=0 raw=1 peak=0.9 peak_pass=1 protected_pass=0",
                         "phase=seed index=0 raw=1 peak=1.5 peak_pass=0 protected_pass=1").replace(
        "phase=seed index=0 raw=1 peak=1.5 peak_pass=0 protected_pass=1 stereo_required=1 stereo_pass=1",
        "phase=seed index=0 raw=1 peak=1.5 peak_pass=0 protected_pass=1 stereo_required=1 stereo_pass=1 peak_reason=3 ceiling_db_tp=0")


def repaired():
    text = baseline().replace("fresh_cap=1", "fresh_cap=1 repair_cap=2").replace(
        "seed_trials=8 idir_trials=6 qualification_attempts=14 fresh_attempts=1 total_attempts=15",
        "seed_trials=8 repair_trials=1 idir_trials=6 qualification_attempts=15 fresh_attempts=1 total_attempts=16").replace(
        f"center={graph(2)}", f"center={graph(60)}")
    attenuation = 20 * math.log10(1.5) + .1
    return text + "\n" + "\n".join([
        f"Canonical music repair trial index=0 parent=0 parent_peak=1.5 attenuation_db={attenuation:.17g} prior_gain_db=0 parent_gain_db=5 repaired_gain_db={5-attenuation:.17g} measured=1 admissible=1 balanced=0.5 chosen=1 elapsed_us=100",
        f"Canonical music repair graph index=0 sha256={graph(60)}",
        f"Canonical music winner graph role=repair sha256={graph(60)}",
        "Canonical music observation phase=repair index=0 raw=0.5 peak=0.9 peak_pass=1 protected_pass=1 stereo_required=1 stereo_pass=1",
        *[f"Canonical music trial domain phase=repair index=0 domain={d} loss=0.5 raw_pct=4" for d in range(4)],
    ])


class PeakRepairTests(unittest.TestCase):
    def test_equal_budget_measured_repair(self):
        value = compare(baseline(), repaired(), MANIFEST)
        self.assertEqual(value["status"], "measured-comparison")
        self.assertEqual(value["repair_trials"][0]["parent"], 0)
        self.assertFalse(value["authorizes_product_apply"])
        self.assertFalse(value["nonregressing_improvement"])
        self.assertEqual(value["experiment_attempts"]["total_attempts"], 16)

    def test_repair_parent_and_new_graph_are_not_interchangeable(self):
        for other in (repaired().replace("parent=0 parent_peak", "parent=1 parent_peak"),
                      repaired().replace("peak_reason=3", "peak_reason=1"),
                      repaired().replace("parent_peak=1.5", "parent_peak=1.4"),
                      repaired().replace("attenuation_db=3.", "attenuation_db=4."),
                      repaired().replace("balanced=0.5 chosen=1", "balanced=1 chosen=1"),
                      repaired().replace("parent_gain_db=5", "parent_gain_db=4"),
                      repaired().replace("prior_gain_db=0", "prior_gain_db=2"),
                      repaired().replace(f"repair graph index=0 sha256={graph(60)}", f"repair graph index=0 sha256={graph(1)}"),
                      repaired().replace(f"center={graph(60)}", f"center={graph(1)}")):
            with self.assertRaises(ValueError):
                compare(baseline(), other, MANIFEST)

    def test_budget_and_seed_evidence_cannot_be_changed(self):
        with self.assertRaises(ValueError):
            compare(baseline(), repaired().replace("repair_trials=1", "repair_trials=0"), MANIFEST)
        other = repaired().replace("phase=seed index=2 domain=0 loss=1 raw_pct=2",
                                   "phase=seed index=2 domain=0 loss=1 raw_pct=3")
        self.assertEqual(compare(baseline(), other, MANIFEST)["status"], "incomparable-seed-screen")
        self.assertEqual(compare(baseline(), baseline().replace("fresh_cap=1", "fresh_cap=1 repair_cap=2"),
                                 MANIFEST)["status"], "inconclusive-no-repair-proposed")


if __name__ == "__main__":
    unittest.main()
