import copy
import unittest

from l3_product_sequential_compare import compare, compare_order, DOMAINS
from l3_mixed_ordinary_endpoint_evidence import SEQUENTIAL_SEQUENCE, LOUDNESS_FIRST_SEQUENCE


def fixture(engine):
    actions = [dict(phase=phase, outcome="no_candidate", slots=6,
                    scores=dict.fromkeys(DOMAINS, 0.0), graph={"elapsed_ms": 1000})
               for phase in SEQUENTIAL_SEQUENCE]
    return dict(schema="rgsml.product-sequential-corpus/1", harness_pass=True,
                formal_qualification=False, engine=engine, commit="a"*40,
                executable_sha256="b"*64, report_sha256="c"*64, case="a-b",
                source="a", reference="b", pair_pcm={"frames": 100, "rate": 44100,
                    "inputs": {"a": {"sha256": "d"*64}, "b": {"sha256": "e"*64}}},
                sequence=list(SEQUENTIAL_SEQUENCE),
                evidence=dict(schema="rgsml.product-sequential-endpoints/1",
                    initial={"pcm": "f"*64, "graph_sha256": "1"*64, "slots": 6},
                    actions=actions, actual_apply_witnesses=[]))


class ComparisonTest(unittest.TestCase):
    def test_signed_delta_without_default_promotion(self):
        v1, v2 = fixture("V1 Product"), fixture("V2")
        v2["evidence"]["actions"][-1]["scores"].update(tonal=12.0, stereo=-4.0,
                                                           total=2.0, dynamics=None)
        result = compare(v1, v2)
        self.assertEqual(result["final_delta_pp"]["tonal"], 12.0)
        self.assertEqual(result["final_delta_pp"]["stereo"], -4.0)
        self.assertIsNone(result["final_delta_pp"]["dynamics"])
        self.assertFalse(result["equal_budget"])
        self.assertFalse(result["authorizes_product_default_change"])

    def test_loudness_order_comparison_matches_domain_occurrences(self):
        late, early = fixture("V2"), fixture("V2")
        for record, order, sequence in ((late, "tonal-first", SEQUENTIAL_SEQUENCE),
                                        (early, "loudness-first", LOUDNESS_FIRST_SEQUENCE)):
            record.update(order=order, sequence=list(sequence), headroom_required=True)
            for i, action in enumerate(record["evidence"]["actions"]):
                action.update(phase=sequence[i], headroom_before_db=6.0,
                              headroom_after_db=6.0, seed_safety=None)
        early["evidence"]["actions"][1]["headroom_before_db"] = 1.0
        early["evidence"]["actions"][1]["seed_safety"] = dict(observed=4, peak_rejected=3,
                                                                protected_rejected=2, stereo_rejected=1)
        early["evidence"]["actions"][-1]["scores"]["tonal"] = -2.0
        result = compare_order(late, early)
        self.assertEqual(result["actions"][0]["early_phase"], "Sequential-2-Tonal")
        self.assertEqual(result["actions"][0]["headroom_before_early_minus_late_db"], -5.0)
        self.assertEqual(result["actions"][0]["early_seed_safety"]["peak_rejected"], 3)
        self.assertEqual(result["actions"][4]["occurrence"], 2)
        self.assertEqual(result["final_early_minus_late_pp"]["tonal"], -2.0)
        self.assertTrue(result["descriptive_only"])
        early["pair_pcm"]["frames"] += 1
        with self.assertRaises(ValueError):
            compare_order(late, early)

    def test_different_input_or_initial_state_rejected(self):
        v1, v2 = fixture("V1"), fixture("V2")
        variants = []
        bad = copy.deepcopy(v2)
        bad["pair_pcm"]["inputs"]["a"]["sha256"] = "9"*64
        variants.append(bad)
        bad = copy.deepcopy(v2)
        bad["evidence"]["initial"]["graph_sha256"] = "9"*64
        variants.append(bad)
        bad = copy.deepcopy(v2)
        bad["evidence"]["initial"]["pcm"] = "9"*64
        variants.append(bad)
        bad = copy.deepcopy(v2)
        bad["harness_pass"] = False
        variants.append(bad)
        bad = copy.deepcopy(v2)
        bad["engine"] = "V1"
        variants.append(bad)
        for variant in variants:
            with self.assertRaises(ValueError):
                compare(v1, variant)


if __name__ == "__main__":
    unittest.main()
