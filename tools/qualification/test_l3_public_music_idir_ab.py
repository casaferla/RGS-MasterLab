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
        # Identically absent identities are not a valid shared provenance.
        for key in ("commit", "executable_sha256", "decoder"):
            left, right = copy.deepcopy(base), copy.deepcopy(exp)
            left[key] = right[key] = None
            with self.assertRaises(ValueError):
                bind_arm_identity(left, right, "one")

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

    def test_actual_measured_coupling_and_fresh_same_candidate_delta(self):
        def arm(values, measured, coupled, total):
            names = ("Tonal", "Dynamics", "Stereo", "Loudness")
            return dict(status="diagnostic-ready", attempts={"total_attempts":total},
                        trials={"idir":{"measured":measured,"gain_coupled_measured":coupled}},
                        fresh_proximity={"domains":{n:{"available":True,"raw_pct":v}
                                                    for n,v in zip(names,values)},
                                         "complete_total_pct":sum(values)/4})
        a = arm([3,5,7,90], 2, 0, 11)
        b = arm([4,6,9,80], 4, 2, 13)
        r = comparison_outcome(a,b)
        self.assertEqual(r["status"], "measured-comparison")
        self.assertFalse(r["authorizes_product_apply"])
        self.assertFalse(r["equal_actual_attempts"])
        self.assertEqual(r["baseline_min_four_pct"],3)
        self.assertEqual(r["experiment_min_four_pct"],4)
        self.assertEqual(r["achieved_delta_pp"]["Loudness"],-10)
        b["fresh_proximity"]["domains"]["Tonal"]["available"] = False
        self.assertIsNone(comparison_outcome(a,b)["experiment_min_four_pct"])
        b["trials"]["idir"]["gain_coupled_measured"] = 0
        self.assertEqual(comparison_outcome(a,b)["status"],"inconclusive-no-coupled-trial")
        b["trials"]["idir"]["measured"] = 0
        self.assertEqual(comparison_outcome(a,b)["status"],"inconclusive-no-measured-idir")


if __name__ == "__main__":
    unittest.main()
