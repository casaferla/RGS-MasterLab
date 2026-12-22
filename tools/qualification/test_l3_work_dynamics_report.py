"""Synthetic report-contract tests, not actual audio qualification."""
import unittest
from l3_work_dynamics_report import summarize, compare_control
from test_l3_canonical_quality_report import report as control_report
from l3_music_replay_provenance import EXPECTED

MANIFEST = dict(schema="rgsml.music-replay-provenance/1", wav_sha256=EXPECTED,
                profile="canonical-tonal-refit", commit="a"*40, executable_sha256="b"*64,
                run_id=1, run_attempt=1)


def report():
    rows = ["Work Dynamics fixed sha256="+"f"*64+" attempts=5 amount=1 ceiling=0"]
    for i, gain in enumerate((0, 1, 1.5)):
        good = int(i != 1)
        rows.extend([
            f"Work Dynamics trial index={i} gain={gain} sha256={i+1:064x} admitted={good} fresh={good} pcm=" + ("c"*64 if good else ""),
            f"Canonical music observation phase=work_dynamics index={i} raw=1 peak=0.8 peak_pass=1 protected_pass={good} stereo_required=1 stereo_pass=1 peak_reason=0 ceiling_db_tp=0",
            *[f"Canonical music trial domain phase=work_dynamics index={i} domain={d} loss=1 raw_pct={i-d}" for d in range(4)],
        ])
    rows.append("Work Dynamics completed: diagnostic only, live project unchanged")
    return "\n".join(rows)


class WorkDynamicsReportTests(unittest.TestCase):
    def test_veto_is_valid_measured_outcome(self):
        value = summarize(report(), MANIFEST)
        self.assertEqual(value["attempts"], 5)
        self.assertFalse(value["trials"][1]["admitted"])
        self.assertEqual(value["trials"][1]["achieved"]["Loudness"], -2)
        self.assertIsNone(value["trials"][1]["fresh_pcm_sha256"])
        self.assertFalse(value["authorizes_product_apply"])

    def test_reject_incomplete_or_inconsistent_evidence(self):
        for changed in (
            report().replace("attempts=5", "attempts=6"),
            report().replace("amount=1 ceiling=0", "amount=0.68 ceiling=0"),
            report().replace("gain=1.5", "gain=2"),
            report().replace("protected_pass=0", "protected_pass=1"),
            report().replace("admitted=1 fresh=1", "admitted=1 fresh=0"),
            report().replace("domain=3 loss=1", "domain=2 loss=1"),
        ):
            with self.subTest(changed=changed), self.assertRaises(ValueError):
                summarize(changed, MANIFEST)

    def test_same_context_full_amount_control(self):
        control = control_report().replace("global=0.8 tonal=0.9 dynamics=0.85 stereo=0.95 loudness=0.9",
                                           "global=1 tonal=1 dynamics=1 stereo=1 loudness=1")
        witness_text = report().replace("fixed sha256="+"f"*64, "fixed sha256="+"a"*64)
        value = compare_control(summarize(witness_text, MANIFEST), control, MANIFEST)
        self.assertEqual(value["trials"][2]["delta_vs_control_pp"]["Dynamics"], -19)
        with self.assertRaises(ValueError):
            compare_control(summarize(witness_text, MANIFEST), control_report(), MANIFEST)
        with self.assertRaises(ValueError):
            compare_control(summarize(report(), MANIFEST), control, MANIFEST)

    def test_reject_wrong_input_identity(self):
        with self.assertRaises(ValueError):
            summarize(report(), dict(MANIFEST, wav_sha256={}))


if __name__ == "__main__":
    unittest.main()
