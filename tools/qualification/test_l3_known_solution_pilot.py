"""Fast policy/provenance checks; no fake DSP qualification."""
import os
import unittest
from unittest.mock import patch
from pathlib import Path

from l3_known_solution_pilot import env_for, attest_generation, matched_pcm, attest_oracle

A, B, C = "a"*64, "b"*64, "c"*64
GEN = dict(source=A, reference=B, graph=C, frames=44100*120)
FIXED = f"V2 AB fixed sha256={A} graph={C} total_cap=32 amount=1 ceiling=0\n"
PCM = f"Known solution replay PCM: source={A} fixed={A} reference={B}\n"


class KnownSolutionPilot(unittest.TestCase):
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
