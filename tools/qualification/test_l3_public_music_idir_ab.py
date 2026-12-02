import tempfile
import unittest
from pathlib import Path
from l3_public_music_corpus import digest
from l3_public_music_idir_ab import select_cases, bind_arm_identity, load_bound_report, comparison_outcome


def case(name, *, gain=True, others=(2,), mask=5, passed=True):
    return dict(id=name, source="a", reference="b", category="fixture", harness_pass=passed,
                idir_context=dict(input_gain_active=gain, other_active_slots=list(others), eligible_mask=mask))


class PublicIDIRComparisonTests(unittest.TestCase):
    def test_selects_at_most_two_eligible_actual_starts_not_highest_scores(self):
        manifest = {"cases": [case("gain-only", others=(), mask=1), case("bypassed", gain=False),
                              case("failed", passed=False), case("no-coordinate", mask=1),
                              case("first"), case("second"), case("third")]}
        pairs, skipped = select_cases(manifest)
        self.assertEqual([p[0] for p in pairs], ["first", "second"])
        self.assertEqual(skipped, {"gain-only": "gain-only-idir-start",
                                   "bypassed": "no-active-input-gain-at-idir-start",
                                   "failed": "baseline-harness-unavailable",
                                   "no-coordinate": "no-eligible-ordinary-non-gain-coordinate",
                                   "third": "bounded-case-limit"})
        with self.assertRaises(ValueError):
            select_cases(manifest, 3)


if __name__ == "__main__":
    unittest.main()
