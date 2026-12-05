import unittest
from l3_mixed_ordinary_endpoint_evidence import attach_graph_evidence, parse_report, SEQUENTIAL_SEQUENCE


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
