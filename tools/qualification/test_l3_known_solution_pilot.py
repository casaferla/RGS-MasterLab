"""Fast policy/provenance checks; no fake DSP qualification."""
import os
import unittest
from unittest.mock import patch
from pathlib import Path

from l3_known_solution_pilot import (env_for, attest_generation, matched_pcm, attest_oracle,
                                     frozen_distances, distance_recovery, trial_equivalence, attest_blocked_objective)

A, B, C = "a"*64, "b"*64, "c"*64
GEN = dict(source=A, reference=B, graph=C, frames=44100*120)
FIXED = f"V2 AB fixed sha256={A} graph={C} total_cap=32 amount=1 ceiling=0\n"
PCM = f"Known solution replay PCM: source={A} fixed={A} reference={B}\n"


class KnownSolutionPilot(unittest.TestCase):
    def test_frozen_distance_recovery_does_not_invent_threshold(self):
        fixed = [dict(requested=True, current=True, complete=True, p_close=False,
                      c_close=False, coverage=.9, baseline=.2, candidate=.2)
                 for _ in range(4)]
        equivalent = [dict(r, candidate=.01, c_close=True) for r in fixed]
        self.assertEqual(distance_recovery(fixed, equivalent)["status"], "native_metric_equivalent")
        partial = [dict(r) for r in fixed]
        partial[2].update(candidate=.15)
        partial[3].update(candidate=.3)
        outcome = distance_recovery(fixed, partial)
        self.assertEqual(outcome["status"], "partial_measured_recovery")
        self.assertEqual(outcome["closer"], [2])
        self.assertEqual(outcome["farther"], [3])
        equivalent[1]["coverage"] = .8
        self.assertEqual(distance_recovery(fixed, equivalent)["status"], "equivalence_undetermined")
        equivalent[1]["coverage"] = .9
        equivalent[1]["complete"] = False
        self.assertEqual(distance_recovery(fixed, equivalent)["status"], "equivalence_undetermined")
        self.assertEqual(distance_recovery(fixed, fixed)["status"], "no_measured_distance_reduction")
        self.assertEqual(distance_recovery(fixed, None)["status"], "equivalence_undetermined")

    def test_equivalent_rejected_trial_requires_complete_native_evidence(self):
        fixed = [dict(requested=True, current=True, complete=True, p_close=False,
                      c_close=False, coverage=.9, baseline=.2, candidate=.2)
                 for _ in range(4)]
        header = "Known solution trial: arm=V1-16 phase=seed index=0 measured=1 admitted=0 observed=1 peak_pass=1 protected_pass=0 stereo_pass=1"
        evidence = "\n".join(f"Known solution trial distance: arm=V1-16 phase=seed index=0 domain={d} requested=1 current=1 complete=1 p_close=0 c_close=1 coverage=0.9 baseline=0.2 candidate=0.01"
                             for d in range(4))
        result = trial_equivalence(header+"\n"+evidence, "V1-16", fixed, {"calls":1})
        self.assertEqual(result["status"], "equivalent_guard_rejected")
        self.assertEqual(result["guard_rejected"], [("seed",0)])
        self.assertTrue(result["complete"])
        result = trial_equivalence(header+"\n"+evidence.replace("c_close=1","c_close=0"),
                                   "V1-16", fixed, {"calls":2})
        self.assertEqual(result["status"], "inconclusive")
        self.assertFalse(result["complete"])
        result = trial_equivalence(header+"\n"+evidence.replace("c_close=1","c_close=0"),
                                   "V1-16", fixed, {"calls":1})
        self.assertEqual(result["status"], "no_equivalent_measured")

    def test_distance_evidence_requires_all_four_native_rows(self):
        report = "\n".join(f"Known solution distance: role=AB-oracle domain={d} requested=1 current=1 complete=1 p_close=0 c_close=1 coverage=0.9 baseline=0.2 candidate=0.01"
                           for d in range(4))
        self.assertTrue(all(r["c_close"] for r in frozen_distances(report, "AB-oracle")))
        self.assertIsNone(frozen_distances(report, "V1-16"))
        with self.assertRaises(ValueError):
            frozen_distances(report.splitlines()[0], "AB-oracle")
        with self.assertRaises(ValueError):
            frozen_distances(report.replace("candidate=0.01", "candidate=-1"), "AB-oracle")

    def test_blind_environment_removes_oracle_and_old_search_flags(self):
        with patch.dict(os.environ, {"RGSML_L3_KNOWN_SOLUTION_ORACLE":"gain",
                                     "RGSML_L3_V2_PARALLEL_ONLY":"1",
                                     "RGSML_AM_PAR_REPLAY_MODE":"parallel"}, clear=False):
            env = env_for("blind", Path("source.wav"), Path("reference.wav"))
        self.assertNotIn("RGSML_L3_KNOWN_SOLUTION_ORACLE", env)
        self.assertNotIn("RGSML_L3_KNOWN_SOLUTION_GENERATE", env)
        self.assertNotIn("RGSML_L3_V2_PARALLEL_ONLY", env)
        self.assertEqual(env["RGSML_L3_KNOWN_SOLUTION_MATCHED_AB"], "1")
        self.assertEqual(env["RGSML_AM_PAR_REPLAY_MODE"], "serial")
        with self.assertRaises(ValueError):
            env_for("blind", Path("source.wav"), Path("reference.wav"), "gain")

    def test_generator_and_oracle_are_separate(self):
        for mode in ("generate", "oracle"):
            env = env_for(mode, Path("source.wav"), Path("reference.wav"), "gain")
            self.assertNotIn("RGSML_L3_KNOWN_SOLUTION_MATCHED_AB", env)
            self.assertEqual(env["RGSML_L3_KNOWN_SOLUTION_" + mode.upper()], "gain")
        self.assertNotIn("RGSML_L3_BENCH_REFERENCE_WAV",
                         env_for("generate", Path("source.wav"), Path("reference.wav"), "gain"))

    def test_generation_requires_nontrivial_exact_readback(self):
        report = (f"Known solution generated: case=gain graph={C} frames={GEN['frames']} rate=44100 exact_readback=1\n"
                  f"Known solution PCM: source={A} reference={B}\n")
        self.assertEqual(attest_generation(report,"gain"), GEN)
        with self.assertRaises(ValueError):
            attest_generation(report.replace(B,A), "gain")
        with self.assertRaises(ValueError):
            attest_generation(report.replace("exact_readback=1","exact_readback=0"), "gain")

    def test_unavailable_objective_requires_native_evidence(self):
        evidence = ("Known solution blocked objective: domain=1 missing=1 met=6 residual=0 coverage=0.7\n"
                    "Known solution blocked complete: unchanged owner, no search or Product publication\n")
        self.assertEqual(len(attest_blocked_objective(evidence)),1)
        for bad in (evidence.replace("missing=1","missing=0"),
                    evidence.replace("residual=0","residual=1"),
                    evidence.replace("coverage=0.7","coverage=0.59"),
                    evidence+"V2 AB budget arm=V1-16\n"):
            with self.assertRaises(ValueError):
                attest_blocked_objective(bad)

    def test_immutable_fixed_and_oracle_failure_classification(self):
        self.assertEqual(matched_pcm(PCM+FIXED,GEN)["sha256"],A)
        with self.assertRaises(ValueError):
            matched_pcm(PCM.replace(f"fixed={A}",f"fixed={C}")+FIXED,GEN)
        record=attest_oracle(PCM+FIXED+"Known solution oracle: terminal=unavailable\n",GEN)
        self.assertEqual(record["witness"]["terminal"],"unavailable")
        self.assertEqual(record["scores"],{})
        with self.assertRaises(ValueError):
            attest_oracle(PCM+FIXED+"Known solution oracle: terminal=unavailable\nV2 AB arm=V1-16 terminal=no_proposal\n",GEN)


if __name__ == "__main__":
    unittest.main()
