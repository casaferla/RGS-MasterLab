import unittest

from l3_engine_fixture_trace import extract

DIGEST = "a" * 64
LINES = [
    f"begin baseline={DIGEST} attempts=2 fresh=1",
    f"seed index=0 graph={DIGEST} measured=1 admissible=1 obs=1",
    f"idir pass=0 block=0 center={DIGEST} graph={DIGEST} measured=1 admissible=1 accepted=1 obs=2",
    f"stop=1 passes=1 choice=1 graph={DIGEST}",
    f"selected ticket=fixed/canonical/{DIGEST} population={DIGEST} raw=1",
    f"fresh ticket=fixed/canonical/{'b'*64} population={DIGEST} pcm={DIGEST}",
    "end",
]


def report(lines):
    return "\n".join("QINFO  : Fixture PE4 exact fixture: "+line for line in lines) + (
        "\nPASS   : Fixture::canonicalNativeIdirRunsRealGainFixture(absent-P2)\n")


class FixtureTraceTest(unittest.TestCase):
    def test_extract_exact_order_and_distinct_receipts(self):
        self.assertEqual(extract(report(LINES)), LINES)
        changed = list(LINES)
        changed[2] = changed[2].replace("accepted=1", "accepted=0")
        self.assertNotEqual(extract(report(changed)), extract(report(LINES)))

    def test_missing_and_reused_receipt_rejected(self):
        for bad in (LINES[:-1], LINES[:1]+LINES[2:], LINES+LINES,
                    [line.replace("b"*64, DIGEST) for line in LINES]):
            with self.assertRaises(ValueError):
                extract(report(bad))


if __name__ == "__main__":
    unittest.main()
