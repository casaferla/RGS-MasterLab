import unittest
from l3_music_replay_profile import outputs, resolve, routing


class ProfileTests(unittest.TestCase):
    def test_tonal_geometry_isolated_profile(self):
        value = outputs(resolve("push", head_message="research [music=canonical-tonal-geometry]"))
        self.assertEqual(value["quality"], "true")
        self.assertEqual(value["canonical_tonal_geometry"], "true")
        for key in ("canonical_tonal_refit", "canonical_adaptive_dynamics", "canonical_live_owner",
                    "canonical_parallel", "canonical_recovery"):
            self.assertEqual(value[key], "false")
        self.assertEqual(outputs("quality")["canonical_tonal_geometry"], "false")

    def test_adaptive_dynamics_isolated_profile(self):
        value = outputs(resolve("push", head_message="research [music=canonical-adaptive-dynamics]"))
        self.assertEqual(value["quality"], "true")
        self.assertEqual(value["canonical_adaptive_dynamics"], "true")
        for key in ("canonical_tonal_refit", "canonical_live_owner", "canonical_parallel",
                    "canonical_recovery", "canonical_peak_repair", "legacy_parallel"):
            self.assertEqual(value[key], "false")
        self.assertEqual(outputs("quality")["canonical_adaptive_dynamics"], "false")

    def test_v2_ab_is_explicit_and_isolated(self):
        profile = "engine-v2-ab"
        value = outputs(resolve("push", head_message=f"qualification [music={profile}]"))
        self.assertEqual(value, outputs(resolve("workflow_dispatch", profile)))
        self.assertEqual(value["engine_v2_ab"], "true")
        self.assertTrue(all(v == "false" for k, v in value.items()
                            if k not in ("profile", "engine_v2_ab")))
        self.assertEqual(routing(profile), dict(profile=profile, run_music="true",
            run_public="false", run_rates="false"))

    def test_known_solution_pilot_is_diagnostic_only(self):
        profile = "known-solution-pilot"
        self.assertEqual(resolve("push", head_message=f"ci [music={profile}]"), profile)
        self.assertEqual(resolve("workflow_dispatch", profile), profile)
        self.assertEqual(routing(profile), dict(profile=profile, run_music="false",
            run_public="true", run_rates="false"))
        self.assertTrue(all(v == "false" for k, v in outputs(profile).items() if k != "profile"))

    def test_expensive_jobs_are_explicit_and_orthogonal(self):
        for profile in ("product-only", "public-corpus", "engine-v2-corpus", "engine-v2-domains", "engine-v2-loudness-recheck", "product-sequential-corpus", "product-sequential-v2", "product-sequential-v2-loudness-first"):
            self.assertEqual(resolve("push", head_message=f"ci [music={profile}]"), profile)
            self.assertEqual(resolve("workflow_dispatch", profile), profile)
            self.assertTrue(all(v == "false" for k, v in outputs(profile).items() if k != "profile"))
        self.assertEqual(routing("product-only"), dict(profile="product-only",
            run_music="false", run_public="false", run_rates="false"))
        for profile in ("public-corpus", "canonical-endpoints", "canonical-actual-endpoints", "engine-v2-corpus", "engine-v2-domains", "engine-v2-loudness-recheck", "product-sequential-corpus", "product-sequential-v2", "product-sequential-v2-loudness-first"):
            self.assertEqual(routing(profile), dict(profile=profile,
                run_music="false", run_public="true", run_rates="false"))
        for profile in ("quality", "historical-quality-recovery", "canonical-product-parity", "canonical-live-owner"):
            self.assertEqual(routing(profile), dict(profile=profile,
                run_music="true", run_public="false", run_rates="false"))
        self.assertEqual(routing("canonical-native-rates"), dict(profile="canonical-native-rates",
            run_music="true", run_public="false", run_rates="true"))
        with self.assertRaises(ValueError):
            routing("typo")

    def test_push_is_quality_only(self):
        profile = resolve("push", head_message="ordinary DSP change")
        self.assertEqual(profile, "quality")
        self.assertEqual(outputs(profile)["legacy_serial"], "false")
        self.assertEqual(outputs(profile)["legacy_parallel"], "false")

    def test_explicit_transition(self):
        result = outputs(resolve("push", head_message="qualification [music=transition]"))
        self.assertTrue(all(result[k] == "true" for k in (
            "quality", "legacy_serial", "legacy_parallel", "dynamics_order",
            "legacy_compare", "transition_compare")))

    def test_parity_and_order_are_distinct(self):
        parity = outputs(resolve("workflow_dispatch", "legacy-parity"))
        order = outputs(resolve("workflow_dispatch", "dynamics-order"))
        self.assertEqual(parity["legacy_compare"], "true")
        self.assertEqual(parity["dynamics_order"], "false")
        self.assertEqual(order["legacy_serial"], "false")
        self.assertEqual(order["legacy_parallel"], "true")
        self.assertEqual(order["dynamics_order"], "true")
        self.assertEqual(order["legacy_compare"], "false")

    def test_canonical_parity_runs_only_canonical_arms(self):
        value = outputs(resolve("push", head_message="research [music=canonical-parity]"))
        self.assertEqual(value["quality"], "true")
        self.assertEqual(value["canonical_parallel"], "true")
        for key in ("legacy_serial", "legacy_parallel", "legacy_compare", "dynamics_order", "transition_compare"):
            self.assertEqual(value[key], "false")
        self.assertEqual(outputs("quality")["canonical_parallel"], "false")

    def test_endpoints_is_explicit_and_never_implicitly_runs_parity(self):
        result = outputs(resolve("push", head_message="milestone [music=canonical-endpoints]"))
        self.assertEqual(result, outputs(resolve("workflow_dispatch", "canonical-endpoints")))
        self.assertEqual(result["canonical_endpoints"], "true")
        self.assertTrue(all(v == "false" for k, v in result.items()
                            if k not in ("profile", "canonical_endpoints")))
        self.assertEqual(outputs("quality")["canonical_endpoints"], "false")

    def test_legacy_ordinary_apply_runs_only_recovered_product(self):
        value = outputs(resolve("push", head_message="qualification [music=legacy-ordinary-apply]"))
        self.assertEqual(value, outputs(resolve("workflow_dispatch", "legacy-ordinary-apply")))
        self.assertEqual(value["legacy_ordinary_apply"], "true")
        self.assertTrue(all(v == "false" for k, v in value.items()
                            if k not in ("profile", "legacy_ordinary_apply")))
        self.assertEqual(routing("legacy-ordinary-apply"), dict(profile="legacy-ordinary-apply",
            run_music="true", run_public="false", run_rates="false"))

    def test_mixed_ordinary_endpoints_excludes_all_other_music_arms(self):
        profile = "mixed-ordinary-endpoints"
        value = outputs(resolve("push", head_message=f"qualification [music={profile}]"))
        self.assertEqual(value, outputs(resolve("workflow_dispatch", profile)))
        self.assertEqual(value["mixed_ordinary_endpoints"], "true")
        self.assertTrue(all(v == "false" for k, v in value.items()
                            if k not in ("profile", "mixed_ordinary_endpoints")))
        self.assertEqual(routing(profile), dict(profile=profile,
            run_music="true", run_public="false", run_rates="false"))

    def test_engine_ab_serial_reuses_mixed_witness_and_never_implicitly_runs(self):
        profile = "engine-ab-serial"
        value = outputs(resolve("push", head_message=f"qualification [music={profile}]"))
        self.assertEqual(value, outputs(resolve("workflow_dispatch", profile)))
        self.assertEqual(value["engine_ab_serial"], "true")
        self.assertEqual(value["mixed_ordinary_endpoints"], "true")
        self.assertTrue(all(v == "false" for k, v in value.items()
                            if k not in ("profile", "engine_ab_serial", "mixed_ordinary_endpoints")))
        self.assertEqual(routing(profile), dict(profile=profile, run_music="true",
            run_public="false", run_rates="false"))
        for ordinary in ("product-only", "quality", "mixed-ordinary-endpoints"):
            self.assertEqual(outputs(ordinary)["engine_ab_serial"], "false")

    def test_engine_ab_parallel_is_isolated_and_not_implicitly_serial(self):
        profile = "engine-ab-parallel"
        value = outputs(resolve("push", head_message=f"qualification [music={profile}]"))
        self.assertEqual(value, outputs(resolve("workflow_dispatch", profile)))
        self.assertEqual(value["engine_ab_parallel"], "true")
        self.assertEqual(value["mixed_ordinary_endpoints"], "true")
        self.assertTrue(all(v == "false" for k, v in value.items()
                            if k not in ("profile", "engine_ab_parallel", "mixed_ordinary_endpoints")))
        self.assertEqual(routing(profile), dict(profile=profile, run_music="true",
            run_public="false", run_rates="false"))
        for ordinary in ("product-only", "quality", "mixed-ordinary-endpoints", "engine-ab-serial"):
            self.assertEqual(outputs(ordinary)["engine_ab_parallel"], "false")

    def test_ordinary_topology_reuses_one_current_control_without_legacy(self):
        value = outputs(resolve("push", head_message="research [music=ordinary-topology]"))
        self.assertEqual(value, outputs(resolve("workflow_dispatch", "ordinary-topology")))
        self.assertTrue(all(value[k] == "true" for k in ("quality", "ordinary_topology")))
        self.assertTrue(all(v == "false" for k, v in value.items()
                            if k not in ("profile", "quality", "ordinary_topology")))
        self.assertEqual(routing("ordinary-topology"), dict(profile="ordinary-topology",
            run_music="true", run_public="false", run_rates="false"))

    def test_historical_recovery_profile_is_focused(self):
        value = outputs(resolve("push", head_message="research [music=historical-quality-recovery]"))
        self.assertEqual(value, outputs(resolve("workflow_dispatch", "historical-quality-recovery")))
        self.assertTrue(all(value[k] == "true" for k in ("quality", "legacy_serial", "historical_quality_recovery")))
        self.assertTrue(all(v == "false" for k, v in value.items()
                            if k not in ("profile", "quality", "legacy_serial", "historical_quality_recovery")))

    def test_product_parity_is_focused(self):
        value = outputs(resolve("push", head_message="focused [music=canonical-product-parity]"))
        self.assertEqual(value, outputs(resolve("workflow_dispatch", "canonical-product-parity")))
        self.assertEqual(value["canonical_product_parity"], "true")
        self.assertTrue(all(v == "false" for k, v in value.items()
                            if k not in ("profile", "canonical_product_parity")))

    def test_recovery_is_a_distinct_same_wav_experiment(self):
        value = outputs(resolve("push", head_message="research [music=canonical-recovery]"))
        self.assertEqual(value["quality"], "true")
        self.assertEqual(value["canonical_recovery"], "true")
        for key in ("canonical_parallel", "legacy_serial", "legacy_parallel", "legacy_compare",
                    "dynamics_order", "transition_compare"):
            self.assertEqual(value[key], "false")
        self.assertEqual(outputs("quality")["canonical_recovery"], "false")
        self.assertEqual(outputs("canonical-parity")["canonical_recovery"], "false")

    def test_coverage_is_a_distinct_same_wav_experiment(self):
        value = outputs(resolve("push", head_message="research [music=canonical-coverage]"))
        self.assertEqual(value["quality"], "true")
        self.assertEqual(value["canonical_coverage"], "true")
        for key in ("canonical_recovery", "canonical_parallel", "legacy_serial", "legacy_parallel",
                    "legacy_compare", "dynamics_order", "transition_compare"):
            self.assertEqual(value[key], "false")
        self.assertEqual(outputs("quality")["canonical_coverage"], "false")

    def test_complement_is_an_explicit_same_wav_experiment(self):
        value = outputs(resolve("push", head_message="research [music=canonical-complement]"))
        self.assertEqual(value["quality"], "true")
        self.assertEqual(value["canonical_complement"], "true")
        for key in ("canonical_coverage", "canonical_recovery", "canonical_parallel",
                    "legacy_serial", "legacy_parallel", "legacy_compare", "transition_compare", "dynamics_order"):
            self.assertEqual(value[key], "false")
        self.assertEqual(outputs("quality")["canonical_complement"], "false")

    def test_idir_only_and_suite_share_one_baseline(self):
        idir = outputs(resolve("push", head_message="research [music=canonical-idir]"))
        suite = outputs(resolve("push", head_message="research [music=canonical-quality-suite]"))
        for key in ("quality", "canonical_idir"):
            self.assertEqual(idir[key], "true")
            self.assertEqual(suite[key], "true")
        for key in ("canonical_recovery", "canonical_coverage", "canonical_complement", "canonical_suite"):
            self.assertEqual(idir[key], "false")
            self.assertEqual(suite[key], "true")
        for key in ("canonical_parallel", "legacy_serial", "legacy_parallel", "legacy_compare",
                    "transition_compare", "dynamics_order"):
            self.assertEqual(suite[key], "false")
            self.assertEqual(idir[key], "false")

    def test_headroom_is_an_explicit_isolated_arm(self):
        value = outputs(resolve("push", head_message="research [music=canonical-headroom]"))
        self.assertEqual(value["quality"], "true")
        self.assertEqual(value["canonical_headroom"], "true")
        for key in ("canonical_recovery", "canonical_coverage", "canonical_complement",
                    "canonical_idir", "canonical_suite", "canonical_parallel", "legacy_serial", "legacy_parallel"):
            self.assertEqual(value[key], "false")
        self.assertEqual(outputs("canonical-quality-suite")["canonical_headroom"], "false")

    def test_headroom_complement_reuses_one_headroom_arm(self):
        value = outputs(resolve("push", head_message="research [music=canonical-headroom-complement]"))
        for key in ("quality", "canonical_headroom", "canonical_headroom_complement"):
            self.assertEqual(value[key], "true")
        for key in ("canonical_recovery", "canonical_coverage", "canonical_complement",
                    "canonical_idir", "canonical_suite", "canonical_parallel",
                    "canonical_live_owner", "legacy_serial", "legacy_parallel"):
            self.assertEqual(value[key], "false")
        self.assertEqual(outputs("canonical-headroom")["canonical_headroom_complement"], "false")
        self.assertEqual(outputs("canonical-live-owner")["canonical_headroom_complement"], "false")

    def test_live_owner_isolated_from_legacy_and_other_arms(self):
        value = outputs(resolve("push", head_message="owner qualification [music=canonical-live-owner]"))
        self.assertEqual(value["quality"], "true")
        self.assertEqual(value["canonical_live_owner"], "true")
        self.assertEqual(outputs("quality")["canonical_live_owner"], "false")
        for key in ("legacy_serial", "legacy_parallel", "canonical_parallel", "canonical_idir",
                    "canonical_headroom", "canonical_suite", "dynamics_order"):
            self.assertEqual(value[key], "false")

    def test_native_rate_profile_is_explicit_and_preserves_original_owner(self):
        value = outputs(resolve("push", head_message="qualification [music=canonical-native-rates]"))
        self.assertEqual(value, outputs(resolve("workflow_dispatch", "canonical-native-rates")))
        for key in ("quality", "canonical_live_owner", "canonical_native_rates"):
            self.assertEqual(value[key], "true")
        self.assertTrue(all(v == "false" for k, v in value.items()
                            if k not in ("profile", "quality", "canonical_live_owner", "canonical_native_rates")))
        for profile in ("quality", "canonical-live-owner", "canonical-live-quality"):
            self.assertEqual(outputs(profile)["canonical_native_rates"], "false")

    def test_live_quality_combines_owner_with_equal_budget_research(self):
        value = outputs(resolve("push", head_message="mega lot [music=canonical-live-quality]"))
        self.assertEqual(value, outputs(resolve("workflow_dispatch", "canonical-live-quality")))
        for key in ("quality", "canonical_live_owner", "canonical_headroom",
                    "canonical_headroom_complement", "canonical_idir", "canonical_idir_reserved"):
            self.assertEqual(value[key], "true")
        for key in ("legacy_serial", "legacy_parallel", "canonical_parallel",
                    "canonical_recovery", "canonical_coverage", "canonical_complement",
                    "canonical_suite", "dynamics_order", "transition_compare"):
            self.assertEqual(value[key], "false")

    def test_reserved_idir_is_explicit_isolated_profile(self):
        value = outputs(resolve("push", head_message="research [music=canonical-idir-reserved]"))
        self.assertEqual(value, outputs(resolve("workflow_dispatch", "canonical-idir-reserved")))
        self.assertEqual(value["quality"], "true")
        self.assertEqual(value["canonical_idir_reserved"], "true")
        for key in ("canonical_idir", "canonical_live_owner", "canonical_headroom",
                    "canonical_headroom_complement", "canonical_suite", "legacy_serial",
                    "legacy_parallel", "canonical_parallel", "dynamics_order"):
            self.assertEqual(value[key], "false")
        self.assertEqual(outputs("canonical-idir")["canonical_idir_reserved"], "false")
        self.assertEqual(outputs("canonical-live-quality")["canonical_idir_reserved"], "true")

    def test_peak_repair_is_explicit_isolated_profile(self):
        value = outputs(resolve("push", head_message="research [music=canonical-peak-repair]"))
        self.assertEqual(value, outputs(resolve("workflow_dispatch", "canonical-peak-repair")))
        self.assertEqual(value["quality"], "true")
        self.assertEqual(value["canonical_peak_repair"], "true")
        for key in ("canonical_idir", "canonical_idir_reserved", "canonical_live_owner",
                    "canonical_headroom", "canonical_complement", "canonical_parallel",
                    "legacy_serial", "legacy_parallel", "dynamics_order"):
            self.assertEqual(value[key], "false")
        self.assertEqual(outputs("quality")["canonical_peak_repair"], "false")
        self.assertEqual(outputs("canonical-live-quality")["canonical_peak_repair"], "false")

    def test_live_repair_retains_owner_without_repeating_other_arms(self):
        value = outputs(resolve("push", head_message="focused [music=canonical-live-repair]"))
        self.assertEqual(value, outputs(resolve("workflow_dispatch", "canonical-live-repair")))
        for key in ("quality", "canonical_live_owner", "canonical_peak_repair"):
            self.assertEqual(value[key], "true")
        for key in ("canonical_idir", "canonical_idir_reserved", "canonical_headroom",
                    "canonical_headroom_complement", "canonical_complement",
                    "canonical_parallel", "legacy_serial", "legacy_parallel", "canonical_suite"):
            self.assertEqual(value[key], "false")

    def test_headroom_idir_reuses_only_combined_control_and_coupled_arm(self):
        value = outputs(resolve("push", head_message="focused [music=canonical-headroom-idir]"))
        self.assertEqual(value, outputs(resolve("workflow_dispatch", "canonical-headroom-idir")))
        for key in ("quality", "canonical_headroom_complement", "canonical_headroom_idir"):
            self.assertEqual(value[key], "true")
        for key in ("canonical_headroom", "canonical_idir", "canonical_idir_reserved",
                    "canonical_live_owner", "canonical_peak_repair", "canonical_suite",
                    "legacy_serial", "legacy_parallel", "canonical_parallel"):
            self.assertEqual(value[key], "false")
        self.assertEqual(outputs("canonical-headroom-complement")["canonical_headroom_idir"], "false")
        self.assertEqual(outputs("quality")["canonical_headroom_idir"], "false")

    def test_peak_repair_idir_reuses_only_repair_control_and_coupled_arm(self):
        value = outputs(resolve("push", head_message="focused [music=canonical-peak-repair-idir]"))
        self.assertEqual(value, outputs(resolve("workflow_dispatch", "canonical-peak-repair-idir")))
        for key in ("quality", "canonical_peak_repair", "canonical_peak_repair_idir", "canonical_live_owner"):
            self.assertEqual(value[key], "true")
        for key in ("canonical_headroom", "canonical_headroom_complement", "canonical_headroom_idir",
                    "canonical_idir", "canonical_idir_reserved",
                    "canonical_suite", "legacy_serial", "legacy_parallel", "canonical_parallel"):
            self.assertEqual(value[key], "false")
        self.assertEqual(outputs("canonical-peak-repair")["canonical_peak_repair_idir"], "false")
        self.assertEqual(outputs("quality")["canonical_peak_repair_idir"], "false")

    def test_tonal_refit_isolated_same_wav_experiment(self):
        value = outputs(resolve("push", head_message="research [music=canonical-tonal-refit]"))
        self.assertEqual(value, outputs(resolve("workflow_dispatch", "canonical-tonal-refit")))
        self.assertEqual(value["quality"], "true")
        self.assertEqual(value["canonical_tonal_refit"], "true")
        self.assertTrue(all(v == "false" for k, v in value.items()
                            if k not in ("profile", "quality", "canonical_tonal_refit")))
        self.assertEqual(outputs("quality")["canonical_tonal_refit"], "false")

    def test_commit_body_does_not_opt_in(self):
        self.assertEqual(resolve("push", head_message="Docs\n[music=transition]"), "quality")

    def test_invalid_and_ambiguous_are_errors(self):
        for message in ("[music=bogus]", "[music=quality] [music=transition]", "[music=quality"):
            with self.subTest(message=message), self.assertRaises(ValueError):
                resolve("push", head_message=message)
        with self.assertRaises(ValueError):
            resolve("workflow_dispatch", "bogus")


if __name__ == "__main__":
    unittest.main()
