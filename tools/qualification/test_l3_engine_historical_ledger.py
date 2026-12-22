import unittest

from l3_engine_historical_ledger import parse_action_ledgers, compare_action_ledgers


JOINT = """QINFO  : Fixture Mixed ordinary music Joint: outcome=actual_numerical_pass PCM=hash
QINFO  : Fixture Mixed ordinary graph Joint: before=hash after=hash elapsed=2:46.4
QINFO  : Fixture Mixed ordinary music verification:
Diagnostic: completed
Trials: 10 total calls incl. fresh; ledger: 8 seed / 0 complement / 1 IDIR
Additional phases: 0 peak repair / 0 tonal gain
Ledger outcomes: 9 measured, 4 admissible; fresh replay calls: 1
Parallel seed companions: 0; serial fallbacks: 0
IDIR: 2 passes, 0 accepted changes, stop code 2
"""
SEQUENTIAL = """QINFO  : Fixture Mixed ordinary music Sequential-Tonal: outcome=no_candidate unchanged PCM=hash
QINFO  : Fixture Mixed ordinary music negative diagnostics:
Diagnostic: completed
Trials: 6 total calls incl. fresh; ledger: 6 seed / 0 complement / 0 IDIR
Additional phases: 0 peak repair / 0 tonal gain
Ledger outcomes: 6 measured, 0 admissible; fresh replay calls: 0
Parallel seed companions: 0; serial fallbacks: 0
PASS   : Fixture
"""


class HistoricalLedgerTest(unittest.TestCase):
    def test_action_counts_and_stop(self):
        data = parse_action_ledgers(JOINT + SEQUENTIAL)
        self.assertEqual(data["Joint"]["evaluations"], 9)
        self.assertEqual(data["Joint"]["fresh"], 1)
        self.assertEqual(data["Joint"]["idir_terminal"], [2, 0, 2])
        self.assertEqual(data["Sequential-Tonal"]["admissible"], 0)
        self.assertIsNone(data["Sequential-Tonal"]["idir_terminal"])
        self.assertTrue(compare_action_ledgers([{"action_ledgers": data}] * 2))
        changed = parse_action_ledgers(JOINT.replace("9 measured, 4 admissible", "9 measured, 3 admissible") + SEQUENTIAL)
        self.assertFalse(compare_action_ledgers([{"action_ledgers": data}, {"action_ledgers": changed}]))

    def test_absence_is_not_zero(self):
        missing = parse_action_ledgers(JOINT + SEQUENTIAL.split("Trials:")[0])
        self.assertIsNone(missing["Sequential-Tonal"])
        self.assertIsNone(compare_action_ledgers([{"action_ledgers": missing}]))
        self.assertIsNone(compare_action_ledgers([{}]))

    def test_reject_incomplete_or_impossible_counts(self):
        for bad in (JOINT.replace("10 total", "11 total"),
                    JOINT.replace("4 admissible", "10 admissible"),
                    JOINT.replace("Additional phases: 0 peak repair / 0 tonal gain\n", ""),
                    JOINT + JOINT):
            with self.assertRaises(ValueError):
                parse_action_ledgers(bad)


if __name__ == "__main__":
    unittest.main()
