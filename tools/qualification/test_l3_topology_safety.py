"""Cheap contract checks for explicit rejection diagnostics."""
import unittest
from l3_historical_quality_recovery import topology_safety


def record(name="merged-peq", peak=1, peak_reason=0, protected=1, required=1,
           stereo=1, stereo_reason=0, cutoff=-1):
    return (f"Canonical topology safety name={name} peak_pass={peak} peak_reason={peak_reason} "
            f"protected_pass={protected} stereo_required={required} stereo_pass={stereo} "
            f"stereo_reason={stereo_reason} stereo_cutoff={cutoff}")


class TopologySafetyTests(unittest.TestCase):
    def test_independent_gate_evidence(self):
        report = record() + "\n" + record("split-peq", protected=0, stereo=0, stereo_reason=6, cutoff=1)
        result = topology_safety(report, {"merged-peq", "split-peq"})
        self.assertTrue(result["merged-peq"]["peak_pass"])
        self.assertFalse(result["split-peq"]["protected_pass"])
        self.assertFalse(result["split-peq"]["stereo_pass"])
        self.assertEqual(result["split-peq"]["stereo_cutoff"], 1)

    def test_rejects_missing_duplicate_and_conflicting_records(self):
        for report in ("", record() + "\n" + record(), record(peak=0), record(stereo=1, stereo_reason=6)):
            with self.subTest(report=report), self.assertRaises(ValueError):
                topology_safety(report, {"merged-peq"})

    def test_no_stereo_gate_for_mono(self):
        result = topology_safety(record(required=0, stereo_reason=-1), {"merged-peq"})
        self.assertTrue(result["merged-peq"]["stereo_pass"])
        self.assertIsNone(result["merged-peq"]["stereo_cutoff"])


if __name__ == "__main__":
    unittest.main()
