import unittest
from compare_l3_canonical_quality_history import compare
from l3_canonical_quality_report import bind_provenance, summary
from l3_music_replay_provenance import EXPECTED
from test_l3_canonical_quality_report import report


def artifact(commit="c", raw=20, ready=True):
    text = report(ready).replace("raw_pct=20", f"raw_pct={raw}")
    return bind_provenance(summary(text), dict(schema="rgsml.music-replay-provenance/1",
        wav_sha256=EXPECTED, profile="quality", commit=commit*40,
        executable_sha256="e"*64, run_id=102, run_attempt=1))


class QualityHistoryTests(unittest.TestCase):
    def test_matched_benchmark_delta(self):
        lines = compare(artifact(), artifact("d", 30))
        self.assertIn("Total | 20.000000% | 30.000000% | +10.000000", lines)

    def test_new_budget_is_not_directly_comparable(self):
        a, b = artifact(), artifact("d", 30)
        b["caps"]["total_cap"] = 32
        self.assertTrue(any("Not directly comparable: caps" in x for x in compare(a, b)))

    def test_no_conforming_candidate_not_zero(self):
        lines = compare(artifact(), artifact("d", ready=False))
        self.assertTrue(any("no achieved delta" in x for x in lines))

    def test_changed_fixed_suppresses_delta(self):
        a, b = artifact(), artifact("d", 30)
        b["fixed_digest"] = "b"*64
        self.assertTrue(any("Not directly comparable: fixed_digest" in x for x in compare(a,b)))

    def test_timing_not_controlled_speed_claim(self):
        self.assertTrue(any("not a controlled speed A/B" in x for x in compare(artifact(), artifact("d"))))


if __name__ == "__main__":
    unittest.main()
