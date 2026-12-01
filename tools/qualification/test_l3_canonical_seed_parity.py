"""Synthetic parity report contracts, independent of actual DSP qualification."""
import unittest
from compare_l3_canonical_seed_parity import compare
from test_l3_canonical_quality_report import report


def graph(n):
    return f"{n:064x}"


def arm(lanes=1, ready=True, companions=4):
    rows = [report(ready),
            f"Canonical music concurrency requested_seed_lanes={lanes} dependent_idir_lanes=1",
            f"Canonical music concurrency outcome parallel_requested={int(lanes==2)} companion_completed={companions if lanes==2 else 0} serial_fallbacks={4-companions if lanes==2 else 0}"]
    for i in range(8):
        rows.append(f"Canonical music seed graph index={i} sha256={graph(i+1)}")
    for i in range(6):
        rows.append(f"Canonical music IDIR graph index={i} center={graph(2)} trial={graph(9+i)}")
    rows.append(f"Canonical music winner graph role=seed sha256={graph(2)}")
    if ready:
        rows.extend([f"Canonical music winner graph role=selected sha256={graph(9)}",
                     f"Canonical music winner graph role=fresh sha256={graph(9)}",
                     f"Canonical music fingerprint role=selected sha256={graph(100)}",
                     f"Canonical music fingerprint role=fresh sha256={graph(101)}"])
    return "\n".join(rows)


def complement_arm(lanes=1):
    text = arm(lanes).replace("fresh_cap=1", "fresh_cap=1 complement_cap=2").replace(
        "seed_trials=8 idir_trials=6 qualification_attempts=14 fresh_attempts=1 total_attempts=15",
        "seed_trials=8 complement_trials=1 idir_trials=6 qualification_attempts=15 fresh_attempts=1 total_attempts=16").replace(
            f"center={graph(2)}", f"center={graph(50)}").replace(
                "phase=seed index=2 domain=0 loss=1 raw_pct=2",
                "phase=seed index=2 domain=0 loss=1 raw_pct=3")
    return text + "\n" + "\n".join([
        "Canonical music complement trial index=0 parent=1 donor=2 advantage_pp=1 measured=1 admissible=1 balanced=0.5 chosen=1 elapsed_us=100",
        f"Canonical music complement graph index=0 sha256={graph(50)}",
        f"Canonical music winner graph role=complement sha256={graph(50)}",
        "Canonical music observation phase=complement index=0 raw=0.5 peak=0.9 peak_pass=1 protected_pass=1 stereo_required=1 stereo_pass=1",
        *[f"Canonical music trial domain phase=complement index=0 domain={d} loss=0.5 raw_pct=4" for d in range(4)],
    ])


class CanonicalSeedParityTests(unittest.TestCase):
    def test_complement_trial_must_reconcile_and_become_idir_center(self):
        self.assertEqual(compare(complement_arm(), complement_arm(2))["status"], "qualified-parity")
        for changed in (
            complement_arm(2).replace("parent=1 donor=2", "parent=1 donor=0"),
            complement_arm(2).replace("advantage_pp=1", "advantage_pp=50"),
            complement_arm(2).replace("balanced=0.5 chosen=1", "balanced=1 chosen=1"),
            complement_arm(2).replace("complement_trials=1", "complement_trials=0"),
            complement_arm(2).replace(f"center={graph(50)}", f"center={graph(2)}"),
        ):
            with self.assertRaises(ValueError):
                compare(complement_arm(), changed)

    def test_qualified_requires_actual_companion(self):
        value = compare(arm(), arm(2))
        self.assertEqual(value["status"], "qualified-parity")
        self.assertEqual(value["companion_completed"], 4)
        self.assertFalse(value["authorizes_product_apply"])

    def test_only_inline_is_inconclusive(self):
        self.assertEqual(compare(arm(), arm(2, companions=0))["status"], "inconclusive-no-companion")

    def test_negative_is_not_quality_success(self):
        value = compare(arm(ready=False), arm(2, ready=False))
        self.assertEqual(value["status"], "matched-negative-outcome")

    def test_different_role_coverage_policy_is_incomparable(self):
        other = arm(2).replace("standalone_role_coverage=0", "standalone_role_coverage=1")
        self.assertEqual(compare(arm(), other)["status"], "incomparable-fixed-or-policy")

    def test_different_gain_hypothesis_policy_is_incomparable(self):
        other = arm(2).replace("bounded_input_gain_hypotheses=0", "bounded_input_gain_hypotheses=1")
        self.assertEqual(compare(arm(), other)["status"], "incomparable-fixed-or-policy")

    def test_different_headroom_policy_or_fixed_peak_is_incomparable(self):
        left = arm().replace("standalone_role_coverage=0","standalone_role_coverage=0 fixed_headroom_gain_hypotheses=0")
        right = arm(2).replace("standalone_role_coverage=0","standalone_role_coverage=0 fixed_headroom_gain_hypotheses=0")
        context = "\nCanonical music gain context fixed_peak=0.5 residual_db=4 prior_gain_db=0"
        left += context
        right += context
        self.assertEqual(compare(left, right)["status"], "qualified-parity")
        self.assertEqual(compare(left, right.replace("fixed_peak=0.5", "fixed_peak=0.6"))["status"],
                         "incomparable-fixed-or-policy")
        self.assertEqual(compare(left, right.replace("fixed_headroom_gain_hypotheses=0", "fixed_headroom_gain_hypotheses=1"))["status"],
                         "incomparable-fixed-or-policy")

    def test_different_fixed_is_incomparable(self):
        other = arm(2).replace("role=fixed sha256="+"a"*64, "role=fixed sha256="+"b"*64)
        self.assertEqual(compare(arm(), other)["status"], "incomparable-fixed-or-policy")

    def test_observation_difference_is_not_parity(self):
        other = arm(2).replace("phase=seed index=0 raw=1", "phase=seed index=0 raw=2")
        self.assertIn("observation", compare(arm(), other)["differences"])

    def test_different_unattempted_seed_is_not_parity(self):
        other = arm(2).replace("seed index=8 disposition=3 tonal=2", "seed index=8 disposition=3 tonal=3")
        self.assertIn("seed", compare(arm(), other)["differences"])

    def test_different_fresh_measurement_is_not_parity(self):
        other = arm(2).replace("role=fresh sha256="+graph(101), "role=fresh sha256="+graph(102))
        self.assertIn("fresh numerical population", compare(arm(), other)["differences"])

    def test_timing_does_not_change_numerical_parity(self):
        other = arm(2).replace("elapsed_us=100", "elapsed_us=60")
        self.assertEqual(compare(arm(), other)["status"], "qualified-parity")

    def test_memory_is_observed_not_invented_and_not_a_numerical_gate(self):
        serial = arm() + "\nCanonical music process_memory available=1 working_set=100 peak_working_set=200 private_commit=120 peak_pagefile=300"
        parallel = arm(2) + "\nCanonical music process_memory available=1 working_set=140 peak_working_set=250 private_commit=160 peak_pagefile=350"
        result = compare(serial, parallel)
        self.assertEqual(result["status"], "qualified-parity")
        self.assertEqual(result["parallel_process_memory_bytes"]["peak_working_set"], 250)
        self.assertIsNone(compare(arm(), arm(2))["serial_process_memory_bytes"])
        with self.assertRaises(ValueError):
            compare(serial, parallel.replace("peak_working_set=250", "peak_working_set=50"))

    def test_rejected_trial_cannot_become_center_even_in_matching_arms(self):
        def bad(text):
            return text.replace(f"IDIR graph index=2 center={graph(2)}", f"IDIR graph index=2 center={graph(10)}")
        with self.assertRaises(ValueError):
            compare(bad(arm()), bad(arm(2)))

    def test_unaccepted_final_candidate_is_invalid(self):
        def bad(text):
            return text.replace("role=selected sha256="+graph(9), "role=selected sha256="+graph(10)).replace(
                "role=fresh sha256="+graph(9), "role=fresh sha256="+graph(10))
        with self.assertRaises(ValueError):
            compare(bad(arm()), bad(arm(2)))

    def test_admitted_seed_is_required(self):
        def bad(text):
            return text.replace("winner graph role=seed sha256="+graph(2), "winner graph role=seed sha256="+graph(1))
        with self.assertRaises(ValueError):
            compare(bad(arm()), bad(arm(2)))

    def test_missing_graph_is_invalid(self):
        other = arm(2).replace(f"Canonical music seed graph index=0 sha256={graph(1)}\n", "")
        with self.assertRaises(ValueError):
            compare(arm(), other)

    def test_wrong_companion_counts_are_invalid(self):
        with self.assertRaises(ValueError):
            compare(arm(), arm(2).replace("companion_completed=4", "companion_completed=3"))

    def test_missing_fresh_fingerprint_is_invalid(self):
        with self.assertRaises(ValueError):
            compare(arm(), arm(2).replace("Canonical music fingerprint role=fresh", "Other fingerprint role=fresh"))


if __name__ == "__main__":
    unittest.main()
