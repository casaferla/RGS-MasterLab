import unittest
from l3_mixed_ordinary_endpoint_evidence import parse_report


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
