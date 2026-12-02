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

    def test_exact_arm_provenance(self):
        import copy
        base = dict(idir_mode="standard", diagnostic_only=True, commit="a"*40, executable_sha256="b"*64,
                    rate=44100, amount=[1]*5, policy="Strict", decoder={"sha256":"c"*64}, sources={"a":{}})
        base["cases"] = [dict(case("one"), pair_pcm={"frames": 44100*120, "inputs": {"a": {"sha256":"d"*64}}})]
        exp = copy.deepcopy(base)
        exp["idir_mode"] = "coupled"
        self.assertEqual(bind_arm_identity(base, exp, "one")[0]["id"], "one")
        for key in ("commit", "executable_sha256", "rate", "policy", "decoder", "sources"):
            changed = copy.deepcopy(exp)
            changed[key] = "different"
            with self.assertRaises(ValueError):
                bind_arm_identity(base, changed, "one")
        changed = copy.deepcopy(exp)
        changed["cases"][0]["pair_pcm"]["frames"] -= 1
        with self.assertRaises(ValueError):
            bind_arm_identity(base, changed, "one")
        with self.assertRaises(ValueError):
            bind_arm_identity(base, dict(exp, cases=exp["cases"]*2), "one")

    def test_report_hash_binds_comparison_to_exact_bytes(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            path = root / "one.txt"
            path.write_text("native report", encoding="utf-8")
            evidence = dict(id="one", report_sha256=digest(path))
            self.assertEqual(load_bound_report(root, evidence), "native report")
            path.write_text("replacement report", encoding="utf-8")
            with self.assertRaises(ValueError):
                load_bound_report(root, evidence)
            path.unlink()
            with self.assertRaises(ValueError):
                load_bound_report(root, evidence)


if __name__ == "__main__":
    unittest.main()
