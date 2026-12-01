"""Synthetic report-contract tests; no DSP or quality claims."""
import unittest
from compare_l3_canonical_music import compare


def fixed(role, digest="a" * 64):
    rows = [f"Canonical music fingerprint role={role} sha256={digest}",
            f"Canonical music target role={role} measured=1 raw=4"]
    for d in range(4):
        rows.extend([f"Canonical music loss role={role} domain={d} raw=4 coverage=1",
                     f"Canonical music proximity role={role} domain={d} requested=1 available=1 raw_pct=0 coverage=1 reason=0"])
    return "\n".join(rows)


def legacy():
    return fixed("legacy_fixed") + "\n" + "\n".join(
        [f"Achieved domain {d}: 10.0%" for d in range(4)] + ["Achieved total: 10.0%"])


def canonical(ready=True, digest="a"*64, fresh=1):
    rows = [fixed("fixed", digest),
            "Canonical music begin Fs=44100 slots=6 P2=absent total_cap=16 seed_cap=8 refinement_cap=7 fresh_cap=1",
            f"Canonical music result ready={int(ready)} seed_trials=8 idir_trials=6 qualification_attempts=14 fresh_attempts={fresh} total_attempts={14+fresh} no_improvement=0 refinement_unavailable=0 cancelled=0"]
    if ready:
        rows.extend([f"Canonical music proximity role=fresh domain={d} requested=1 available=1 raw_pct={20+d} coverage=1 reason=0" for d in range(4)])
        rows.append("Canonical music total role=fresh completeness=0 raw_pct=21.5 structural_coverage=1")
    return "\n".join(rows)


class CanonicalComparatorTests(unittest.TestCase):
    def test_comparable_reports_deltas(self):
        lines = compare(legacy(), canonical())
        self.assertIn("Fixed numerical baseline comparable: yes", lines)
        self.assertTrue(any("Tonal | 10.000000% | 20.000000% | +10.000000" in x for x in lines))

    def test_different_digest_refuses_delta(self):
        lines = compare(legacy(), canonical(digest="b"*64))
        self.assertIn("Fixed numerical baseline comparable: no", lines)
        self.assertFalse(any("delta pp" in x for x in lines))

    def test_different_fixed_cost_refuses_delta(self):
        report = canonical().replace("role=fixed measured=1 raw=4", "role=fixed measured=1 raw=5")
        self.assertIn("Fixed numerical baseline comparable: no", compare(legacy(), report))

    def test_no_candidate_is_valid_negative_result(self):
        lines = compare(legacy(), canonical(ready=False, fresh=0))
        self.assertTrue(any("No independently verified diagnostic candidate" in x for x in lines))

    def test_attempt_accounting_is_enforced(self):
        with self.assertRaises(ValueError):
            compare(legacy(), canonical().replace("qualification_attempts=14", "qualification_attempts=13"))

    def test_ready_requires_fresh_attempt(self):
        with self.assertRaises(ValueError):
            compare(legacy(), canonical(fresh=0))

    def test_partial_total_not_reported_as_full(self):
        lines = compare(legacy(), canonical().replace("completeness=0", "completeness=1"))
        self.assertIn("Total | legacy verified | partial/unavailable | unavailable", lines)

    def test_repeated_domain_rejected(self):
        report = canonical() + "\nCanonical music proximity role=fresh domain=0 requested=1 available=1 raw_pct=20 coverage=1 reason=0"
        with self.assertRaises(ValueError):
            compare(legacy(), report)

    def test_already_matched_has_no_candidate_comparison(self):
        lines = compare(legacy(), "Canonical music fixed already satisfies=1")
        self.assertEqual(len(lines), 1)
        self.assertIn("already satisfies", lines[0])


if __name__ == "__main__":
    unittest.main()
