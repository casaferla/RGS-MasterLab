import unittest
from l3_mixed_ordinary_endpoint_evidence import attach_graph_evidence, parse_report, SEQUENTIAL_SEQUENCE, attach_sequential_deltas, LOUDNESS_FIRST_SEQUENCE, attach_headroom_evidence


class EndpointEvidenceTests(unittest.TestCase):
    def setUp(self):
        self.initial = "QINFO: Mixed ordinary music: initial PCM=" + "a"*64 + " slots=6"
        self.joint = ("QINFO: Mixed ordinary music Joint: outcome=actual_numerical_pass PCM="
                      + "b"*64 + " scores=16.1625,5.45,6.1,-2.95,56.05 slots=12")
        self.sequential = ("QINFO: Mixed ordinary music Sequential-Tonal: outcome=no_candidate unchanged PCM="
                           + "b"*64 + " scores=16.1625,5.45,6.1,-2.95,56.05 slots=12")
        self.archive = "QINFO: Mixed ordinary music: archive reopened exact IDs bindings PCM=" + "b"*64

    def report(self, *rows):
        return "\n".join(rows or (self.initial, self.joint, self.sequential, self.archive))

    def graph_report(self):
        return self.report() + "\n" + "\n".join((
            "Mixed ordinary graph: initial SHA256=" + "d"*64,
            "Mixed ordinary graph Joint: before=" + "d"*64 + " after=" + "e"*64 + " elapsed=2:13.4",
            "Mixed ordinary graph Sequential-Tonal: before=" + "e"*64 + " after=" + "e"*64 + " elapsed=0:09.2",
            "Mixed ordinary graph: archive before=" + "e"*64 + " reopened=" + "f"*64 + " nodes bindings and PCM identical",
        ))

    def test_five_sequential_actions_preserve_last_accepted_graph(self):
        actions = []
        graphs = ["Mixed ordinary graph: initial SHA256=" + "d"*64]
        prior = "d"*64
        for i, phase in enumerate(SEQUENTIAL_SEQUENCE):
            if i == 0:
                actions.append(self.joint.replace("Joint:", phase + ":"))
                after = "e"*64
            elif i == 3:
                actions.append(self.sequential.replace("Sequential-Tonal:", phase + ":")
                               .replace("no_candidate", "objective_unavailable")
                               .replace("16.1625,5.45,6.1,-2.95,56.05", ",".join(["unavailable"]*5)))
                after = prior
            else:
                actions.append(self.sequential.replace("Sequential-Tonal:", phase + ":"))
                after = prior
            graphs.append(f"Mixed ordinary graph {phase}: before={prior} after={after} elapsed=0:09.2")
            prior = after
        graphs.append("Mixed ordinary graph: archive before=" + prior + " reopened=" + "f"*64
                      + " nodes bindings and PCM identical")
        report = "\n".join([self.initial, *actions, self.archive, *graphs])
        result = attach_graph_evidence(parse_report(report, SEQUENTIAL_SEQUENCE), report)
        self.assertEqual(result["schema"], "rgsml.product-sequential-endpoints/1")
        self.assertEqual(result["actual_apply_witnesses"], [SEQUENTIAL_SEQUENCE[0]])
        self.assertIsNone(result["actions"][3]["scores"]["loudness"])
        self.assertEqual(result["actions"][4]["graph"]["before"], "e"*64)
        with self.assertRaises(ValueError):
            parse_report(report)
        with self.assertRaises(ValueError):
            parse_report(report.replace("Sequential-5-Tonal", "Sequential-5-Stereo"), SEQUENTIAL_SEQUENCE)
        with self.assertRaises(ValueError):
            parse_report(report.replace(",".join(["unavailable"]*5), "0,0,0,0,0"), SEQUENTIAL_SEQUENCE)

    def test_sequential_deltas_preserve_regressions_and_missing_states(self):
        def row(phase, values):
            return dict(phase=phase, scores=dict(zip(
                ("total", "tonal", "dynamics", "stereo", "loudness"), values)))
        evidence = {"actions": [
            row(SEQUENTIAL_SEQUENCE[0], (10, 20, 10, 5, 5)),
            row(SEQUENTIAL_SEQUENCE[1], (12, 15, 30, 0, 3)),
            row(SEQUENTIAL_SEQUENCE[2], (None, None, None, None, None)),
            row(SEQUENTIAL_SEQUENCE[3], (20, 15, 30, 0, 35)),
            row(SEQUENTIAL_SEQUENCE[4], (23, 30, 28, 0, 34)),
        ]}
        attach_sequential_deltas(evidence)
        self.assertFalse(evidence["first_action_pre_state_measured"])
        first, second, blocked, fourth, fifth = evidence["actions"]
        self.assertIsNone(first["delta_from_previous_action_pp"]["tonal"])
        self.assertEqual(second["delta_from_previous_action_pp"]["dynamics"], 20)
        self.assertEqual(second["cross_domain_regressions_pp"],
                         {"tonal": -5, "stereo": -5, "loudness": -2})
        self.assertIsNone(blocked["delta_from_previous_action_pp"]["total"])
        self.assertIsNone(fourth["delta_from_previous_action_pp"]["loudness"])
        self.assertEqual(fourth["delta_from_first_observed_state_pp"]["loudness"], 30)
        self.assertEqual(fifth["cross_domain_regressions_pp"], {"dynamics": -2, "loudness": -1})
        self.assertEqual(evidence["cross_domain_regression_actions"],
                         [SEQUENTIAL_SEQUENCE[1], SEQUENTIAL_SEQUENCE[4]])

    def test_loudness_first_measured_headroom_and_veto_counts(self):
        actions = []
        graphs = ["Mixed ordinary graph: initial SHA256=" + "d"*64]
        prior = "d"*64
        for i, phase in enumerate(LOUDNESS_FIRST_SEQUENCE):
            if i == 0:
                row = self.joint.replace("Joint:", phase + ":")
                row += "\nFixed M16 linear peak: 0.5\nActual M16 linear peak: 1.0"
                after = "e"*64
            else:
                row = self.sequential.replace("Sequential-Tonal:", phase + ":")
                row += "\nFixed M16 linear peak: 1.0"
                after = prior
            row += "\nSeed safety: observed=4 peak_rejected=3 protected_rejected=2 stereo_rejected=1"
            actions.append(row)
            graphs.append(f"Mixed ordinary graph {phase}: before={prior} after={after} elapsed=0:09.2")
            prior = after
        graphs.append("Mixed ordinary graph: archive before=" + prior + " reopened=" + "f"*64
                      + " nodes bindings and PCM identical")
        report = "\n".join([self.initial, *actions, self.archive, *graphs])
        result = attach_headroom_evidence(
            attach_graph_evidence(parse_report(report, LOUDNESS_FIRST_SEQUENCE), report), report)
        first, second = result["actions"][:2]
        self.assertAlmostEqual(first["headroom_before_db"], 6.020599913279624)
        self.assertEqual(first["headroom_after_db"], 0.0)
        self.assertAlmostEqual(first["headroom_delta_db"], -6.020599913279624)
        self.assertEqual(second["seed_safety"]["peak_rejected"], 3)
        self.assertIsNone(second["actual_peak_linear"])
        self.assertEqual(second["headroom_after_db"], 0.0)
        for bad in (report.replace("observed=4 peak_rejected=3", "observed=2 peak_rejected=3"),
                    report.replace("Actual M16 linear peak: 1.0", "Actual M16 linear peak: 0.9"),
                    report.replace("Fixed M16 linear peak: 0.5", "Fixed M16 linear peak: nan"),
                    report.replace("Fixed M16 linear peak: 0.5", "")):
            with self.assertRaises(ValueError):
                attach_headroom_evidence(parse_report(bad, LOUDNESS_FIRST_SEQUENCE), bad)

    def test_typed_graph_and_timing_bound_to_pcm_outcomes(self):
        report = self.graph_report()
        result = attach_graph_evidence(parse_report(report), report)
        self.assertEqual(result["schema"], "rgsml.mixed-ordinary-endpoints/2")
        self.assertEqual(result["actions"][0]["graph"]["elapsed_ms"], 133400)
        self.assertEqual(result["actions"][1]["graph"]["elapsed_ms"], 9200)
        self.assertEqual(result["actual_apply_witnesses"], ["Joint"])
        self.assertTrue(result["all_domains_comparable"])
        self.assertEqual(result["archive_graph"]["reopened"], "f"*64)

    def test_graph_discontinuity_and_negative_mutation_fail(self):
        report = self.graph_report()
        for bad in (
            report.replace("Sequential-Tonal: before="+"e"*64, "Sequential-Tonal: before="+"d"*64),
            report.replace("after="+"e"*64+" elapsed=0:09.2", "after="+"f"*64+" elapsed=0:09.2"),
            report.replace("archive before="+"e"*64, "archive before="+"d"*64),
            report.replace("elapsed=0:09.2", "elapsed=0:99.2"),
            self.report(),
        ):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                attach_graph_evidence(parse_report(bad), bad)

    def test_signed_actual_and_negative_outcome(self):
        result = parse_report(self.report())
        self.assertFalse(result["both_applied"])
        self.assertTrue(result["actions"][0]["applied"])
        self.assertFalse(result["actions"][1]["applied"])
        self.assertEqual(result["actions"][1]["scores"]["stereo"], -2.95)
        self.assertEqual(result["archive_pcm"], "b"*64)

    def test_two_applies_are_separate(self):
        second = self.sequential.replace("no_candidate unchanged", "actual_numerical_pass").replace("b"*64, "c"*64)
        result = parse_report(self.report(self.initial, self.joint, second, self.archive.replace("b"*64, "c"*64)))
        self.assertTrue(result["both_applied"])

    def test_missing_and_duplicate_witnesses_fail(self):
        for rows in ((self.joint, self.sequential, self.archive),
                     (self.initial, self.joint, self.archive),
                     (self.initial, self.joint, self.joint, self.sequential, self.archive),
                     (self.initial, self.sequential, self.joint, self.archive)):
            with self.subTest(rows=rows), self.assertRaises(ValueError):
                parse_report(self.report(*rows))

    def test_negative_cannot_change_pcm_or_slot_count(self):
        for bad in (self.sequential.replace("b"*64, "c"*64),
                    self.sequential.replace("slots=12", "slots=13"),
                    self.sequential.replace("unchanged ", "")):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                parse_report(self.report(self.initial, self.joint, bad, self.archive))

    def test_total_is_complete_and_matches_signed_domains(self):
        for bad in ("17.64,5.45,6.1,-2.95,56.05",
                    "unavailable,5.45,6.1,-2.95,56.05",
                    "25.0,100.1,0,0,-0.1"):
            row = self.joint.replace("16.1625,5.45,6.1,-2.95,56.05", bad)
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                parse_report(self.report(self.initial, row, self.sequential, self.archive))
        row = self.joint.replace("16.1625,5.45,6.1,-2.95,56.05",
                                 "-25,0,0,-100,0")
        result = parse_report(self.report(self.initial, row, self.sequential, self.archive))
        self.assertEqual(result["actions"][0]["scores"]["total"], -25)

    def test_archive_must_match_last_realized_pcm(self):
        with self.assertRaises(ValueError):
            parse_report(self.report(self.initial, self.joint, self.sequential, self.archive.replace("b"*64, "a"*64)))

    def test_unavailable_is_not_zero(self):
        partial = self.joint.replace("16.1625,5.45", "unavailable,unavailable")
        result = parse_report(self.report(self.initial, partial, self.sequential, self.archive))
        self.assertIsNone(result["actions"][0]["scores"]["total"])
        for bad in ("16.1625,unavailable,6.1,2.95,56.05", "nan,5.45,6.1,2.95,56.05", "16.1625,5.45"):
            row = self.joint.replace("16.1625,5.45,6.1,-2.95,56.05", bad)
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                parse_report(self.report(self.initial, row, self.sequential, self.archive))


if __name__ == "__main__":
    unittest.main()
