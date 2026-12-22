"""Synthetic comparator contracts, not actual musical evidence."""
import unittest
from compare_l3_canonical_tonal_refit import compare
from test_l3_canonical_seed_parity import arm, graph
from test_l3_canonical_gain_recovery import MANIFEST as BASE_MANIFEST


MANIFEST = dict(BASE_MANIFEST, profile="canonical-tonal-refit")


def variant(refit=False, change=True):
    rows = arm().replace("standalone_role_coverage=0",
                         f"standalone_role_coverage=0 robust_tonal_refit={int(refit)}").splitlines()
    for i, line in enumerate(rows):
        if "Canonical music seed index=" in line and "disposition=0" in line:
            index = int(line.split("index=", 1)[1].split()[0])
            if index < 2:
                rows[i] = line.replace("tonal=1", f"tonal={index+1}")
            else:
                rows[i] = line.replace("tonal=1 spectral=0 comp=0",
                                       f"tonal=0 spectral={1+(index-2)%3} comp={(index-2)//3}")
    text = "\n".join(rows)
    for i in range(8):
        for slot in range(6):
            sha = graph(200+i*6+slot)
            if refit and change and i == 1 and slot == 1:
                sha = graph(500)
            text += f"\nCanonical music graph slot seed={i} slot={slot} id=slot-{slot} bypass=0 params_sha256={sha}"
    if refit:
        text += "\nCanonical music tonal refit prefix=1 moves=0 initial_proxy=1 final_proxy=1 changed=0"
        text += "\nCanonical music tonal refit prefix=2 moves=1 initial_proxy=2 final_proxy=1 changed=1"
        if change:
            text = text.replace(f"seed graph index=1 sha256={graph(2)}",
                                f"seed graph index=1 sha256={graph(60)}").replace(
                f"center={graph(2)}", f"center={graph(60)}").replace(
                f"winner graph role=seed sha256={graph(2)}", f"winner graph role=seed sha256={graph(60)}").replace(
                "phase=seed index=1 domain=0 loss=1 raw_pct=2",
                "phase=seed index=1 domain=0 loss=1 raw_pct=5")
    return text


class TonalRefitTests(unittest.TestCase):
    def test_matched_measured_tonal_only(self):
        value = compare(variant(), variant(True), MANIFEST)
        self.assertEqual(value["status"], "measured-comparison")
        self.assertEqual(value["paired_tonal_trials"][0]["achieved_delta_pp"]["Tonal"], 3)
        self.assertFalse(value["authorizes_product_apply"])

    def test_unchanged_graph_does_not_qualify(self):
        self.assertEqual(compare(variant(), variant(True, False), MANIFEST)["status"],
                         "inconclusive-no-measured-refitted-seed")

    def test_non_tonal_control_must_match(self):
        other = variant(True).replace("phase=seed index=2 domain=0 loss=1 raw_pct=2",
                                      "phase=seed index=2 domain=0 loss=1 raw_pct=3")
        self.assertEqual(compare(variant(), other, MANIFEST)["status"], "incomparable-non-tonal-control")

    def test_other_dsp_must_not_change_in_paired_tonal_seed(self):
        other = variant(True).replace(f"params_sha256={graph(206)}", f"params_sha256={graph(501)}")
        self.assertEqual(compare(variant(), other, MANIFEST)["status"], "incomparable-physical-tonal-edit")

    def test_unchanged_tonal_graph_must_measure_identically(self):
        other = variant(True).replace("phase=seed index=0 domain=0 loss=1 raw_pct=2",
                                      "phase=seed index=0 domain=0 loss=1 raw_pct=3")
        self.assertEqual(compare(variant(), other, MANIFEST)["status"],
                         "incomparable-unchanged-tonal-control")

    def test_changed_graph_needs_its_own_prefix_evidence(self):
        other = variant(True).replace("prefix=1 moves=0 initial_proxy=1 final_proxy=1 changed=0",
                                      "prefix=1 moves=1 initial_proxy=1 final_proxy=0.5 changed=1").replace(
            "prefix=2 moves=1 initial_proxy=2 final_proxy=1 changed=1",
            "prefix=2 moves=0 initial_proxy=2 final_proxy=2 changed=0")
        with self.assertRaises(ValueError):
            compare(variant(), other, MANIFEST)

    def test_bad_proxy_audit_is_refused(self):
        with self.assertRaises(ValueError):
            compare(variant(), variant(True).replace("initial_proxy=2 final_proxy=1", "initial_proxy=2 final_proxy=3"), MANIFEST)
        with self.assertRaises(ValueError):
            compare(variant(), variant(True), BASE_MANIFEST)


if __name__ == "__main__":
    unittest.main()
