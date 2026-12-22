"""V2 corpus attestation tests, using synthetic log evidence only."""
import unittest
from l3_public_music_v2 import attest, ARM


def fixture(terminal="verified_candidate"):
    digest = "a" * 64
    fresh = int(terminal in ("verified_candidate", "fresh_rejected"))
    lines = [
        f"V2 AB fixed sha256={digest} graph={digest} total_cap=32 amount=1 ceiling=0",
        "V2 AB mode=parallel-only",
        f"V2 AB budget arm={ARM} total=32 seed=16 idir=12 fresh_reserved=1",
        f"V2 AB arm={ARM} terminal={terminal} seed_cap=16 seeds=2 existing=1 additive=1 calls={4+fresh} receipts=2 fresh={fresh} wall_ms=1000",
        f"V2 AB trial arm={ARM} index=0 measured=1 admissible=1",
        f"V2 AB trial arm={ARM} index=1 measured=1 admissible=0",
        f"V2 AB complement arm={ARM} attempts=0 winner=0 idir_attempts=2",
        "V2 AB parallel only runtime_clean=1 idir_companion_witnessed=1 parallel_ms=1000",
        "V2 AB complete: matched original and Fixed populations, no Product publication",
    ]
    for i in range(7):
        lines.append(f"V2 AB DSP coverage arm={ARM} family=f{i} generated=1 measured=1 admitted=1 verified_winner=0")
    roles = ["AB-fixed"]
    if terminal == "verified_candidate":
        lines.append(f"V2 AB verified arm={ARM} pcm={digest} graph={digest}")
        roles.append(ARM)
    for role in roles:
        for i in range(4):
            lines.append(f"Canonical music proximity role={role} domain={i} raw_pct={i}")
        lines.append(f"Canonical music total role={role} raw_pct=1.5")
    return "\n".join(lines)


class AttestationTests(unittest.TestCase):
    def test_verified(self):
        r = attest(fixture())
        self.assertTrue(r["candidate_ready"])
        self.assertEqual(r["attempt_accounting"]["calls"], 5)
        self.assertEqual(r["scores"]["fresh"]["total"], 1.5)

    def test_rejected_is_not_a_score(self):
        for terminal in ("fresh_rejected", "no_improvement", "no_admissible_candidate", "no_proposal"):
            r = attest(fixture(terminal))
            self.assertFalse(r["candidate_ready"])
            self.assertEqual(r["scores"], {})

    def test_scoped_endpoint_preserves_global_fresh_scores(self):
        report = fixture()
        scoped = report + "\nV2 endpoint scope domain=0 requested_mask=1"
        for line in report.splitlines():
            if "role=AB-fixed " in line:
                scoped += "\n" + line.replace("role=AB-fixed ", "role=AB-fixed-global ")
            if f"role={ARM} " in line:
                scoped += "\n" + line.replace(f"role={ARM} ", "role=AB-fresh-global ")
        result = attest(scoped, 0)
        self.assertEqual(result["fresh_global_scores"]["3"], 3.0)
        self.assertEqual(result["fixed_global_scores"]["total"], 1.5)
        with self.assertRaises(ValueError):
            attest(scoped)
        with self.assertRaises(ValueError):
            attest(scoped, 2)
        with self.assertRaises(ValueError):
            attest(scoped.replace("role=AB-fresh-global ", "role=missing "), 0)

    def test_fixed_already_satisfies_is_not_a_candidate(self):
        lines = [line for line in fixture().splitlines()
                 if "V2 AB fixed " in line or "role=AB-fixed " in line]
        lines += [line.replace("role=AB-fixed ", "role=AB-fixed-global ")
                  for line in list(lines) if "role=AB-fixed " in line]
        lines += ["V2 endpoint scope domain=3 requested_mask=8",
                  "V2 endpoint terminal=fixed_already_satisfies domain=3 calls=0"]
        report = "\n".join(lines)
        result = attest(report, 3)
        self.assertEqual(result["attempt_accounting"]["calls"], 0)
        self.assertFalse(result["candidate_ready"])
        with self.assertRaises(ValueError):
            attest(report.replace("calls=0", "calls=1"), 3)
        with self.assertRaises(ValueError):
            attest(report, 0)

    def test_unavailable_objective_is_attested_but_never_qualified(self):
        lines = [line for line in fixture().splitlines()
                 if "V2 AB fixed " in line or "role=AB-fixed " in line]
        lines += [line.replace("role=AB-fixed ", "role=AB-fixed-global ")
                  for line in list(lines) if "role=AB-fixed " in line]
        lines += ["V2 endpoint scope domain=3 requested_mask=8",
                  "V2 endpoint M11 fixed gate all_met=0 corrective_mask=8",
                  "V2 endpoint Fixed objective status=1 measured=0 detail=frozen target status=1",
                  "V2 endpoint blocked evidence domain=3 missing=1 met=2 residual=0 coverage=0.85 unchanged_owner=1",
                  "V2 endpoint terminal=objective_unavailable domain=3 calls=0"]
        report = "\n".join(lines)
        result = attest(report, 3)
        self.assertEqual(result["outcome"], "objective_unavailable")
        self.assertFalse(result["candidate_ready"])
        self.assertFalse(result["blocked_objective"]["quality_qualified"])
        self.assertEqual(result["scores"], {})
        self.assertEqual(result["attempt_accounting"], {"calls": 0, "fresh": 0})
        for before, after in (("missing=1", "missing=0"), ("residual=0", "residual=1"),
                              ("coverage=0.85", "coverage=0.59"), ("measured=0", "measured=1"),
                              ("all_met=0", "all_met=1"), ("unchanged_owner=1", "unchanged_owner=0"),
                              ("status=1", "status=2"), ("calls=0", "calls=1"),
                              ("terminal=objective_unavailable", "terminal=fixed_already_satisfies")):
            with self.subTest(before=before), self.assertRaises(ValueError):
                attest(report.replace(before, after), 3)
        with self.assertRaises(ValueError):
            attest(report + "\nV2 AB search stage arm=V2-16-parallel stage=completed", 3)

    def test_blocked_summary_never_creates_a_fresh_score(self):
        from l3_public_music_endpoints import summarize
        evidence = dict(missing=1, met=2, residual=0, coverage=0.85,
                        unchanged_owner=True, quality_qualified=False)
        row = dict(id="c-d", source="c", reference="d", category="fixture",
                   harness_pass=True, candidate_ready=False, outcome="objective_unavailable",
                   scores={}, blocked_objective=evidence,
                   attempt_accounting={"calls": 0, "fresh": 0})
        manifest = dict(schema="rgsml.public-corpus/1", diagnostic_only=True,
                        requested_domain=3, cases=[row])
        result = summarize(manifest)
        self.assertEqual(result["objective_unavailable_count"], 1)
        self.assertEqual(result["cases"][0]["blocked_objective"], evidence)
        self.assertEqual(result["fresh_score_statistics_pct"]["Loudness"]["n"], 0)
        self.assertEqual(result["fresh_simultaneous_min_statistics_pct"]["n"], 0)
        with self.assertRaises(ValueError):
            summarize(dict(manifest, cases=[dict(row, candidate_ready=True)]))
        with self.assertRaises(ValueError):
            summarize(dict(manifest, cases=[dict(row, blocked_objective=None)]))

    def test_scoped_summary_uses_global_scores_and_retains_regressions(self):
        from l3_public_music_endpoints import summarize
        fixed = {"0": 0.0, "1": 10.0, "2": 20.0, "3": 30.0, "total": 15.0}
        fresh = {"0": 20.0, "1": 7.0, "2": None, "3": 31.0, "total": 16.0}
        record = dict(id="a-b", source="a", reference="b", category="fixture",
                      harness_pass=True, candidate_ready=True,
                      outcome="qualified_diagnostic_candidate",
                      fixed_scores={"0": 0.0}, scores={"fresh": {"0": 50.0}},
                      fixed_global_scores=fixed, fresh_global_scores=fresh)
        rejected = dict(record, id="b-a", source="b", reference="a",
                        candidate_ready=False, outcome="fixed_already_satisfies")
        manifest = dict(schema="rgsml.public-corpus/1", diagnostic_only=True,
                        requested_domain=0, cases=[record, rejected])
        result = summarize(manifest)
        self.assertEqual(result["score_scope"], "global")
        self.assertEqual(result["isolated_requested_fresh_statistics_pct"]["median"], 50.0)
        self.assertEqual(result["fresh_score_statistics_pct"]["Tonal"]["median"], 20.0)
        self.assertEqual(result["global_delta_statistics_pp"]["Dynamics"]["median"], -3.0)
        self.assertEqual(result["global_delta_statistics_pp"]["Stereo"]["n"], 0)
        self.assertEqual(result["fresh_simultaneous_min_statistics_pct"]["n"], 0)
        self.assertEqual(result["cases"][1]["global_delta_pp"], {})
        with self.assertRaises(ValueError):
            summarize(dict(manifest, cases=[dict(record, fresh_global_scores=None)]))

    def test_seed_safety_by_family_does_not_infer_missing_causes(self):
        report = fixture()
        self.assertIsNone(attest(report)["seed_safety_by_family"])
        report = report.replace("family=f0 generated=1 measured=1 admitted=1",
                                "family=f0 generated=2 measured=2 admitted=1")
        for i in range(7):
            report += f"\nV2 AB trial family arm={ARM} index=0 family=f{i}"
        report += f"\nV2 AB trial family arm={ARM} index=1 family=f0"
        report += f"\nV2 AB trial safety arm={ARM} index=1 peak_pass=0 protected_pass=0 stereo_pass=1"
        result = attest(report)["seed_safety_by_family"]
        self.assertEqual(result["f0"]["rejected_observed"], 1)
        self.assertEqual(result["f0"]["peak_failed"], 1)
        self.assertEqual(result["f0"]["protected_failed"], 1)
        self.assertEqual(result["f0"]["stereo_failed"], 0)
        self.assertEqual(result["f0"]["missing_safety"], 1)
        self.assertEqual(result["f1"]["missing_safety"], 1)
        with self.assertRaises(ValueError):
            attest(report + f"\nV2 AB trial family arm={ARM} index=1 family=f0")
        with self.assertRaises(ValueError):
            attest(report.replace("index=1 peak_pass=0", "index=9 peak_pass=0"))

    def test_mbeq_repair_accounting_and_coverage(self):
        report = fixture().replace("calls=5", "calls=6")
        report += f"\nV2 AB MBEQ proposal arm={ARM} state=6 index=1 capacity=6 active=4 strength=1 zero=0.1 proxy=0.02 reused=0 free=0"
        report += f"\nV2 AB MBEQ repair arm={ARM} attempts=1 winner=1"
        report += f"\nV2 AB MBEQ repair trial arm={ARM} parent=1 strength=0.5 measured=1 admitted=1"
        report += f"\nV2 AB MBEQ seed arm={ARM} index=1"
        report += f"\nV2 AB MBEQ coverage arm={ARM} generated=1 measured=1 admitted=0 verified_winner=1"
        result = attest(report)
        self.assertEqual(result["attempt_accounting"]["mbeq_repair_trials"], 1)
        self.assertEqual(result["mbeq"]["coverage"]["verified_winner"], "1")
        self.assertIsNone(attest(fixture())["mbeq"])
        for old, new in (("calls=6", "calls=5"), ("attempts=1 winner=1", "attempts=2 winner=1"),
                         ("parent=1", "parent=0"), ("strength=0.5 measured", "strength=0.9 measured"),
                         ("active=4", "active=7"), ("proxy=0.02", "proxy=0.2"),
                         ("reused=0 free=0", "reused=1 free=2"),
                         ("measured=1 admitted=0 verified_winner=1", "measured=1 admitted=1 verified_winner=1")):
            with self.subTest(old=old), self.assertRaises(ValueError):
                attest(report.replace(old, new))
        with self.assertRaises(ValueError):
            attest(report + f"\nV2 AB MBEQ seed arm={ARM} index=1")

    def test_invalid_witnesses(self):
        report = fixture()
        for bad in (
            report.replace("parallel-only", "full-parity"),
            report.replace("calls=5", "calls=6"),
            report.replace("runtime_clean=1", "runtime_clean=0"),
            report.replace("fresh=1", "fresh=0"),
            report.replace("V2 AB verified ", "missing "),
            report.replace("domain=3 raw_pct=3", "domain=2 raw_pct=3"),
            report.replace("admissible=1", "admissible=2"),
            report.replace("generated=1", "generated=0"),
            report.replace("no Product publication", "published"),
            report + "\n" + report,
        ):
            with self.subTest(bad=bad[:100]):
                with self.assertRaises((ValueError, KeyError)):
                    attest(bad)


if __name__ == "__main__":
    unittest.main()
