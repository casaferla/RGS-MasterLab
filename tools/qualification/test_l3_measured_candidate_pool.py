import unittest
from l3_measured_candidate_pool import collect
from compare_l3_canonical_music import DOMAIN_NAMES


def fixture():
    fixed = dict(domains={n: dict(requested=True) for n in DOMAIN_NAMES})
    values = {}
    lines = []
    for i, (phase, trial, graph, key) in enumerate((
        ("seed", "seed trial", "seed graph", "sha256"),
        ("idir", "IDIR trial", "IDIR graph", "trial"),
        ("repair", "repair trial", "repair graph", "sha256"),
    )):
        admitted = int(i != 2)
        lines.extend([
            f"Canonical music {trial} index=0 measured=1 admissible={admitted}",
            f"Canonical music {graph} index=0 {key}={i+1:064x}",
            f"Canonical music observation phase={phase} index=0 raw=1 peak_pass=1 protected_pass={admitted} stereo_pass=1",
        ])
        values[(phase, 0)] = {n: dict(raw_pct=i-d) for d, n in enumerate(DOMAIN_NAMES)}
    return "\n".join(lines), fixed, values


class PoolTests(unittest.TestCase):
    def test_only_admitted_distinct_graphs(self):
        report, fixed, values = fixture()
        pool = collect(report, fixed, values)
        self.assertEqual([r["phase"] for r in pool], ["seed", "idir"])
        self.assertEqual(pool[1]["raw_pct"]["Loudness"], -2)

    def test_missing_domain_not_imputed(self):
        report, fixed, values = fixture()
        values[("idir", 0)]["Stereo"]["raw_pct"] = None
        self.assertEqual(len(collect(report, fixed, values)), 1)

    def test_duplicate_graph_identity_rejected(self):
        report, fixed, values = fixture()
        with self.assertRaises(ValueError):
            collect(report.replace(f"trial={2:064x}", f"trial={1:064x}"), fixed, values)

    def test_missing_graph_and_unsafe_admission_rejected(self):
        report, fixed, values = fixture()
        for bad in (report.replace("IDIR graph", "unknown graph"),
                    report.replace("phase=idir index=0 raw=1 peak_pass=1", "phase=idir index=0 raw=1 peak_pass=0")):
            with self.assertRaises(ValueError):
                collect(bad, fixed, values)


if __name__ == "__main__":
    unittest.main()
