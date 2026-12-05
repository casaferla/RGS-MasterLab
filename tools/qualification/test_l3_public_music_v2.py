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
