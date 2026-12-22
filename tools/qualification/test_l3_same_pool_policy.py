import unittest
from l3_same_pool_policy import compare_same_pool
from compare_l3_canonical_music import DOMAIN_NAMES


def fixture(vectors, losses=(1, 1, 1, 1)):
    return dict(fixed_proximity=dict(domains={
        n: dict(requested=True, available=True, raw_pct=0.0) for n in DOMAIN_NAMES}),
        fixed_target=dict(domains={n: dict(loss=v) for n, v in zip(DOMAIN_NAMES, losses)}),
        corrective_domains=[n for n, loss in zip(DOMAIN_NAMES, losses) if loss>0],
        measured_candidate_pool=[
            dict(phase="seed", index=i, sha256=f"{i+1:064x}", raw_pct=dict(zip(DOMAIN_NAMES, values)), raw_target=1.0)
            for i, values in enumerate(vectors)])


class SamePoolPolicyTests(unittest.TestCase):
    def test_mean_and_weakest_choose_different_measured_graphs(self):
        value = compare_same_pool(fixture([(1, 6, 14, 60), (3, 5, 14, 19)]))
        self.assertEqual(value["mean_choice"]["index"], 0)
        self.assertEqual(value["weakest_choice"]["index"], 1)
        self.assertEqual(value["eligible_count"], 2)
        self.assertFalse(value["authorizes_product_apply"])

    def test_disjoint_domain_improvements_do_not_create_joint_success(self):
        value = compare_same_pool(fixture([(6, -1, 2, 20), (1, 5, 0, 9)]))
        self.assertEqual(value["status"], "no-useful-joint-candidate")
        self.assertIsNone(value["mean_choice"])
        self.assertIsNone(value["weakest_choice"])

    def test_noncorrective_domain_must_not_regress(self):
        value = compare_same_pool(fixture([(10, 4, 1, -0.5), (1, 1, 1, 0)], (1, 1, 1, 0)))
        self.assertEqual(value["weakest_choice"]["index"], 1)
        self.assertEqual(value["near"], ["Loudness"])

    def test_unavailable_fixed_is_not_zero(self):
        data = fixture([(1, 2, 3, 4)])
        data["fixed_proximity"]["domains"]["Stereo"]["available"] = False
        self.assertEqual(compare_same_pool(data)["status"], "incomparable-fixed")

    def test_missing_native_mask_is_not_inferred(self):
        data = fixture([(1, 2, 3, 4)])
        del data["corrective_domains"]
        self.assertEqual(compare_same_pool(data)["status"], "incomparable-missing-native-archive")

    def test_identical_index_across_phases_is_not_duplicate_graph(self):
        data = fixture([(1, 6, 14, 60), (3, 5, 14, 19)])
        data["measured_candidate_pool"][1].update(phase="idir", index=0)
        value = compare_same_pool(data)
        self.assertEqual(value["weakest_choice"]["phase"], "idir")
        data["measured_candidate_pool"][1]["sha256"] = data["measured_candidate_pool"][0]["sha256"]
        with self.assertRaises(ValueError):
            compare_same_pool(data)

    def test_equal_domain_scores_use_same_raw_cost_tie_break(self):
        data = fixture([(1, 2, 3, 4), (1, 2, 3, 4)])
        data["measured_candidate_pool"][1]["raw_target"] = 0.5
        result = compare_same_pool(data)
        self.assertEqual(result["mean_choice"]["index"], 1)
        self.assertEqual(result["weakest_choice"]["index"], 1)
        data["measured_candidate_pool"][1]["raw_target"] = 1.0
        result = compare_same_pool(data)
        self.assertEqual(result["mean_choice"]["index"], 0)
        self.assertEqual(result["weakest_choice"]["index"], 0)

    def test_one_requested_domain(self):
        data = fixture([(1, 2, 3, 4), (0, 1, 2, 5)])
        data["corrective_domains"] = ["Loudness"]
        for name in DOMAIN_NAMES[:3]:
            data["fixed_proximity"]["domains"][name]["requested"] = False
            for row in data["measured_candidate_pool"]:
                del row["raw_pct"][name]
        result = compare_same_pool(data)
        self.assertEqual(result["mean_choice"]["index"], 1)
        self.assertEqual(result["weakest_choice"]["index"], 1)


if __name__ == "__main__":
    unittest.main()
