"""Synthetic report-contract tests, not evidence of musical quality."""
import unittest
from l3_canonical_quality_report import summary, bind_provenance
from l3_music_replay_provenance import EXPECTED


def population(role, raw=0, completeness=0):
    rows = [f"Canonical music target role={role} measured=1 raw=4"]
    for i in range(4):
        rows.extend([
            f"Canonical music loss role={role} domain={i} raw=4 coverage=1",
            f"Canonical music proximity role={role} domain={i} requested=1 available=1 raw_pct={raw} coverage=1 reason=0",
        ])
    rows.append(f"Canonical music total role={role} completeness={completeness} raw_pct={raw} structural_coverage=1")
    return rows


def report(ready=True):
    rows = [
        "Canonical music policy bounded_input_gain_hypotheses=0 standalone_role_coverage=0",
        "Canonical music configuration global=0.8 tonal=0.9 dynamics=0.85 stereo=0.95 loudness=0.9 ceiling_db_tp=0",
        "Canonical music begin Fs=44100 slots=6 P2=absent total_cap=16 seed_cap=8 refinement_cap=7 fresh_cap=1",
        "Canonical music phase=4 originals_ms=2 fixed_ms=4 search_ms=12",
        "Canonical music fingerprint role=fixed sha256=" + "a"*64,
        *population("fixed"),
        "Canonical music fixed already satisfies=0",
        f"Canonical music performance first_seed_admissible_us=1000 fresh_us={int(ready)*1000}",
        f"Canonical music result ready={int(ready)} seed_trials=8 idir_trials=6 qualification_attempts=14 fresh_attempts={int(ready)} total_attempts={14+int(ready)} no_improvement=0 refinement_unavailable=0 cancelled=0",
    ]
    for phase, count in (("seed", 8), ("idir", 6)):
        for i in range(count):
            if phase == "seed":
                rows.append(f"Canonical music seed index={i} disposition=0 tonal=1 spectral=0 comp=0 transient=0 side=0 stereo=0 loudness=0 gain_destination=0 gain_fraction=1")
                rows.append(f"Canonical music seed trial index={i} measured=1 admissible={int(i != 0)} balanced={'nan' if i == 0 else '1'} elapsed_us=100")
            else:
                rows.append(f"Canonical music IDIR trial index={i} slot=0 measured=1 admissible=1 accepted={int(i == 0)} elapsed_us=200")
            rows.append(f"Canonical music observation phase={phase} index={i} raw=1 peak=0.9 peak_pass=1 protected_pass={int(phase != 'seed' or i != 0)} stereo_required=1 stereo_pass=1")
            rows.extend(f"Canonical music trial domain phase={phase} index={i} domain={d} loss=1 raw_pct=2" for d in range(4))
    rows.append("Canonical music seed index=8 disposition=3 tonal=2 spectral=0 comp=0 transient=0 side=0 stereo=0 loudness=0 gain_destination=0 gain_fraction=1")
    if ready:
        rows.extend([
            *population("fresh", 20),
            "Canonical music cost raw=4 balanced=1 R=0 C=1 total=1.01 modules=1 bands=0",
            *[f"Canonical music margin domain={d} penalty=0" for d in range(4)],
            "Canonical music fresh conformance context=1 independent_ticket=1 safety=1 bindings=1 proximity=1",
        ])
    rows.append("Canonical music completed: diagnostic only, live project unchanged")
    return "\n".join(rows)


class QualityReportTests(unittest.TestCase):
    def test_live_owner_requires_exact_post_apply_evidence(self):
        manifest = dict(schema="rgsml.music-replay-provenance/1", wav_sha256=EXPECTED,
                        profile="canonical-live-owner", commit="c"*40, executable_sha256="e"*64,
                        run_id=111, run_attempt=1)
        evidence = [
            "Canonical live-owner registry: exact original Product authority",
            "Canonical live-owner checkpoint: staged, exact, nonpublishing",
            "Canonical live-owner publication: actual PCM bit-identical, NOT_VERIFIED, samples=123",
            "Canonical live-owner history: actual Undo Redo PCM bit-identical, stable ordinary IDs",
            "Canonical live-owner fresh PCM SHA256: " + "a"*64,
            "Canonical live-owner persistence: real .rgsml SaveAs and Open, PCM bit-identical, old history retired",
        ]
        with self.assertRaises(ValueError):
            summary(report() + "\n" + "\n".join(evidence))
        evidence.append("Canonical actual numerical: 27 bindings, proximity, M16, protected and stereo PASS; provisional only")
        qualified = bind_provenance(summary(report() + "\n" + "\n".join(evidence)), manifest)
        self.assertTrue(qualified["live_owner_bridge"]["actual_native_numerical_passed"])
        native_rates = dict(manifest, profile="canonical-native-rates")
        self.assertTrue(bind_provenance(qualified, native_rates)["live_owner_bridge"])
        with self.assertRaises(ValueError):
            bind_provenance(summary(report()), native_rates)
        with self.assertRaises(ValueError):
            summary(report() + "\n" + "\n".join(evidence + evidence[-1:]))
        self.assertEqual(qualified["live_owner_bridge"]["pcm_sha256"], "a"*64)
        self.assertFalse(qualified["live_owner_bridge"]["authorizes_verified"])
        live_repair = dict(manifest, profile="canonical-live-repair")
        self.assertTrue(bind_provenance(qualified, live_repair, "baseline")["live_owner_bridge"])
        self.assertIsNone(bind_provenance(summary(report()), live_repair, "experiment").get("live_owner_bridge"))
        with self.assertRaises(ValueError):
            bind_provenance(summary(report()), live_repair, "baseline")
        with self.assertRaises(ValueError):
            bind_provenance(qualified, live_repair, "experiment")
        peak_idir = dict(manifest, profile="canonical-peak-repair-idir")
        standalone_peak = summary(report())
        self.assertTrue(bind_provenance(qualified, peak_idir, "baseline")["live_owner_bridge"])
        self.assertIsNone(bind_provenance(standalone_peak, peak_idir, "experiment").get("live_owner_bridge"))
        with self.assertRaises(ValueError):
            bind_provenance(standalone_peak, peak_idir, "baseline")
        with self.assertRaises(ValueError):
            bind_provenance(qualified, peak_idir, "experiment")
        combined = dict(manifest, profile="canonical-live-quality")
        standalone = summary(report())
        self.assertTrue(bind_provenance(qualified, combined, "baseline")["live_owner_bridge"])
        self.assertIsNone(bind_provenance(standalone, combined, "experiment").get("live_owner_bridge"))
        for payload, arm in ((standalone, "baseline"), (qualified, "experiment"),
                             (standalone, "unknown")):
            with self.subTest(arm=arm), self.assertRaises(ValueError):
                bind_provenance(payload, combined, arm)
        with self.assertRaises(ValueError):
            bind_provenance(summary(report()), manifest)
        with self.assertRaises(ValueError):
            summary(report() + "\n" + "\n".join(evidence[:-1]))
        with self.assertRaises(ValueError):
            bind_provenance(qualified, dict(manifest, profile="quality"))
        inconclusive = "\n".join([evidence[0],
            "Canonical live-owner checkpoint: inconclusive-no-qualified-candidate"])
        with self.assertRaises(ValueError):
            bind_provenance(summary(report() + "\n" + inconclusive), manifest)


    def test_live_owner_history_trace_preserves_closed_certificate(self):
        manifest = dict(schema="rgsml.music-replay-provenance/1", wav_sha256=EXPECTED,
                        profile="canonical-live-owner", commit="c"*40, executable_sha256="e"*64,
                        run_id=655, run_attempt=1)
        evidence = [
            "Canonical live-owner registry: exact original Product authority",
            "Canonical live-owner checkpoint: staged, exact, nonpublishing",
            "Canonical live-owner publication: actual PCM bit-identical, NOT_VERIFIED, samples=123",
            "Canonical live-owner history: actual Undo Redo PCM bit-identical, stable ordinary IDs",
            "Canonical live-owner fresh PCM SHA256: " + "a"*64,
            "Canonical live-owner persistence: real .rgsml SaveAs and Open, PCM bit-identical, old history retired",
            "Canonical actual numerical: 27 bindings, proximity, M16, protected and stereo PASS; provisional only",
        ]
        trace = []
        for redo, generation in ((0, 5), (1, 6)):
            trace.extend([
                f"Canonical live-owner history render begin: redo={redo} revision={14+redo} preview=READY; generation={generation-1}; exact_bindings=no; error=",
                f"Canonical live-owner history render dispatch: redo={redo} preview=RENDERING; generation={generation}; exact_bindings=no; error=",
                f"Canonical live-owner history render transition: redo={redo} elapsed_ms=61 preview=READY; generation={generation}; exact_bindings=yes; error=",
                f"Canonical live-owner history handoff: redo={redo} exact PCM owner and cue retained",
            ])

        def validate(rows):
            return bind_provenance(summary(report() + "\n" + "\n".join(rows)), manifest)

        old = validate(evidence)
        qualified = validate(evidence[:3] + trace + evidence[3:])
        self.assertEqual(qualified, old)
        self.assertFalse(qualified["live_owner_bridge"]["authorizes_verified"])
        for label, bad in (
            ("missing certificate", evidence[:3] + evidence[4:] + trace),
            ("duplicate certificate", evidence + evidence[3:4] + trace),
            ("unknown certificate", evidence + trace + ["Canonical live-owner unknown authority"]),
            ("missing Undo handoff", evidence + trace[:3] + trace[4:]),
            ("duplicate Redo handoff", evidence + trace + trace[-1:]),
            ("duplicate READY transition", evidence + trace[:3] + trace[2:3] + trace[3:]),
            ("wrong order", evidence + trace[4:] + trace[:4]),
            ("malformed trace", evidence + trace + ["Canonical live-owner history render unknown"]),
            ("false READY", evidence + [r.replace("exact_bindings=yes", "exact_bindings=no") for r in trace]),
            ("renderer ERROR", evidence + [r.replace("preview=READY; generation=5; exact_bindings=yes; error=",
                                                        "preview=ERROR; generation=5; exact_bindings=no; error=seam unavailable")
                                            for r in trace]),
        ):
            with self.subTest(label=label), self.assertRaises(ValueError):
                validate(bad)


    def test_provenance_is_required_and_bound(self):
        manifest = dict(schema="rgsml.music-replay-provenance/1", wav_sha256=EXPECTED,
                        profile="quality", commit="c"*40, executable_sha256="e"*64,
                        run_id=102, run_attempt=1)
        result = bind_provenance(summary(report()), manifest)
        self.assertEqual(result["provenance"], manifest)
        with self.assertRaises(ValueError):
            bind_provenance(result, dict(manifest, profile="legacy-parity"))
        with self.assertRaises(ValueError):
            bind_provenance(result, dict(manifest, wav_sha256={}))

    def test_archive_rows_do_not_shadow_result_record(self):
        text = report() + "\nCanonical music seed graph index=1 sha256=" + "a"*64
        text += "\nCanonical music archive center role=overall index=1 sha256=" + "a"*64
        result = summary(text)
        self.assertEqual(result["status"], "diagnostic-ready")
        self.assertEqual(result["archive_nominations"]["overall"]["index"], 1)
        with self.assertRaises(ValueError):
            summary(text.replace("role=overall index=1", "role=overall index=0"))

    def test_ready_reports_raw_complete_total(self):
        result = summary(report())
        self.assertEqual(result["status"], "diagnostic-ready")
        self.assertEqual(result["fresh_proximity"]["complete_total_pct"], 20)
        self.assertFalse(result["authorizes_product_apply"])
        self.assertEqual(result["attempts"]["total_attempts"], 15)

    def test_negative_is_not_verified(self):
        result = summary(report(False))
        self.assertEqual(result["status"], "no-conforming-candidate")
        self.assertNotIn("fresh_proximity", result)

    def test_gain_policy_is_explicit_in_reports(self):
        self.assertFalse(summary(report())["bounded_input_gain_hypotheses"])
        self.assertFalse(summary(report())["standalone_role_coverage"])
        self.assertTrue(summary(report().replace("standalone_role_coverage=0", "standalone_role_coverage=1"))["standalone_role_coverage"])
        self.assertTrue(summary(report().replace("bounded_input_gain_hypotheses=0",
                                                 "bounded_input_gain_hypotheses=1"))["bounded_input_gain_hypotheses"])
        with self.assertRaises(ValueError):
            summary(report().replace("bounded_input_gain_hypotheses=0", "bounded_input_gain_hypotheses=2"))

    def test_actual_amount_and_ceiling_are_retained(self):
        value = summary(report())
        self.assertEqual(value["amounts"]["dynamics"], .85)
        self.assertEqual(value["independent_ceiling_db_tp"], 0)
        with self.assertRaises(ValueError):
            summary(report().replace("global=0.8", "global=1.1"))
        with self.assertRaises(ValueError):
            summary(report().replace("ceiling_db_tp=0", "ceiling_db_tp=1"))

    def test_complete_diagnostic_cost_is_retained(self):
        cost = summary(report())["diagnostic_cost"]
        self.assertEqual(cost["total"], 1.01)
        self.assertEqual(cost["modules"], 1)
        self.assertEqual(cost["margin_penalty"]["Dynamics"], 0)
        with self.assertRaises(ValueError):
            summary(report().replace("margin domain=0 penalty=0", "margin domain=0 penalty=-1"))
        with self.assertRaises(ValueError):
            summary(report().replace("margin domain=1", "margin domain=0"))

    def test_performance_is_reconciled(self):
        value = summary(report())
        self.assertEqual(value["timing_ms"]["first_seed_admissible"], 1)
        self.assertEqual(value["timing_ms"]["seed_qualifications"], .8)
        self.assertEqual(value["timing_ms"]["idir_qualifications"], 1.2)
        with self.assertRaises(ValueError):
            summary(report().replace("first_seed_admissible_us=1000", "first_seed_admissible_us=-1"))
        with self.assertRaises(ValueError):
            summary(report(False).replace("fresh_us=0", "fresh_us=10"))

    def test_idir_termination_reconciles_accepted_trials(self):
        text = report()+"\nCanonical music IDIR summary passes=2 stop=2 accepted=1"
        self.assertEqual(summary(text)["idir_stop"], dict(passes=2,reason="pass-limit",accepted=1))
        for changed in (text.replace("accepted=1","accepted=2"),
                        text.replace("passes=2","passes=3"),
                        text.replace("stop=2","stop=4")):
            with self.assertRaises(ValueError):
                summary(changed)

    def test_idir_eligibility_is_observed_not_inferred(self):
        value = summary(report() + "\nCanonical music IDIR eligibility slot_mask=1 coupled_proposed=0 coupled_dispatched=0")
        self.assertTrue(value["idir_eligibility"]["input_gain_eligible"])
        no_gain = report().replace("slot=0 measured=1", "slot=1 measured=1")
        value = summary(no_gain + "\nCanonical music IDIR eligibility slot_mask=2 coupled_proposed=0 coupled_dispatched=0")
        self.assertFalse(value["idir_eligibility"]["input_gain_eligible"])
        with self.assertRaises(ValueError):
            summary(no_gain + "\nCanonical music IDIR eligibility slot_mask=2 coupled_proposed=1 coupled_dispatched=0")
        with self.assertRaises(ValueError):
            summary(report() + "\nCanonical music IDIR eligibility slot_mask=2 coupled_proposed=0 coupled_dispatched=0")

    def test_idir_start_reconciles_identity_and_active_coordinates(self):
        digest = "d"*64
        text = report() + "\n" + "\n".join([
            f"Canonical music winner graph role=seed sha256={digest}",
            f"Canonical music IDIR graph index=0 center={digest} trial={'e'*64}",
            "Canonical music IDIR eligibility slot_mask=1 coupled_proposed=0 coupled_dispatched=0",
            f"Canonical music IDIR start role=seed sha256={digest} active_mask=9 input_gain_db=1.5",
        ])
        result = summary(text)["idir_start"]
        self.assertTrue(result["input_gain_active"])
        self.assertEqual(result["other_active_slots"], [3])
        self.assertEqual(result["input_gain_stored_db"], 1.5)
        for malformed in (
            text.replace("active_mask=9", "active_mask=8"),
            text.replace("active_mask=9", "active_mask=128"),
            text.replace(f"IDIR start role=seed sha256={digest}", f"IDIR start role=seed sha256={'f'*64}"),
            text.replace(f"center={digest}", f"center={'f'*64}"),
        ):
            with self.assertRaises(ValueError):
                summary(malformed)

    def test_trial_rejection_counters(self):
        result = summary(report())
        self.assertEqual(result["trials"]["seed"]["protected_fail"], 1)
        self.assertEqual(result["trials"]["idir"]["accepted"], 1)

    def test_per_trial_domains_keep_unavailable_and_negative_values(self):
        text = report().replace("phase=seed index=0 domain=0 loss=1 raw_pct=2",
                                "phase=seed index=0 domain=0 loss=nan raw_pct=nan").replace(
                                    "phase=seed index=0 domain=1 loss=1 raw_pct=2",
                                    "phase=seed index=0 domain=1 loss=1 raw_pct=-4")
        value = summary(text)
        self.assertIsNone(value["seed_families"][0]["domains"]["Tonal"]["raw_pct"])
        self.assertEqual(value["seed_families"][0]["domains"]["Dynamics"]["raw_pct"], -4)
        self.assertEqual(len(value["trial_domain_evidence"]), 14)
        for malformed in (
            text.replace("phase=seed index=0 domain=1", "phase=seed index=0 domain=0"),
            text.replace("phase=seed index=0 domain=1", "phase=seed index=90 domain=1"),
            text.replace("phase=seed index=0 domain=1 loss=1", "phase=seed index=0 domain=1 loss=-1"),
        ):
            with self.assertRaises(ValueError):
                summary(malformed)

    def test_role_coverage_distinguishes_excluded_and_joint_hypotheses(self):
        text = report().replace("seed index=1 disposition=0 tonal=1 spectral=0 comp=0",
                                "seed index=1 disposition=0 tonal=1 spectral=0 comp=1").replace(
                                    "seed index=8 disposition=3 tonal=2 spectral=0 comp=0",
                                    "seed index=8 disposition=3 tonal=0 spectral=0 comp=0").replace(
                                    "seed index=8 disposition=3 tonal=0 spectral=0 comp=0 transient=0",
                                    "seed index=8 disposition=3 tonal=0 spectral=0 comp=0 transient=1")
        coverage = summary(text)["seed_role_coverage"]
        self.assertEqual(coverage["tonal"]["attempted"], 8)
        self.assertEqual(coverage["tonal"]["standalone_measured"], 7)
        self.assertEqual(coverage["comp"]["measured"], 1)
        self.assertEqual(coverage["comp"]["standalone_measured"], 0)
        self.assertEqual(coverage["transient"]["budget_excluded"], 1)
        self.assertEqual(coverage["transient"]["measured"], 0)
        self.assertEqual(coverage["p2_drive"]["proposed"], 0)
        with self.assertRaises(ValueError):
            summary(text.replace("tonal=1", "tonal=7", 1))

    def test_fixed_gain_context_is_measured_not_imputed(self):
        text = report()+"\nCanonical music gain context fixed_peak=0.5 residual_db=4 prior_gain_db=0"
        self.assertEqual(summary(text)["gain_context"]["fixed_peak"], 0.5)
        self.assertIsNone(summary(report())["gain_context"])
        self.assertIsNone(summary(text.replace("residual_db=4", "residual_db=nan"))["gain_context"]["residual_db"])
        with self.assertRaises(ValueError):
            summary(text.replace("fixed_peak=0.5", "fixed_peak=-1"))
        with self.assertRaises(ValueError):
            summary(text.replace("residual_db=4", "residual_db=7"))
        with self.assertRaises(ValueError):
            summary(report().replace("standalone_role_coverage=0",
                                     "standalone_role_coverage=0 fixed_headroom_gain_hypotheses=1"))

    def test_idir_policy_is_explicit_and_enforced(self):
        text = report().replace("standalone_role_coverage=0",
            "standalone_role_coverage=0 finer_second_pass=1 gain_coupled_second_pass=1 refine_active_input_gain=1")
        value = summary(text)
        self.assertTrue(value["gain_coupled_second_pass"])
        self.assertTrue(value["refine_active_input_gain"])
        with self.assertRaises(ValueError):
            summary(text.replace("finer_second_pass=1", "finer_second_pass=0"))
        with self.assertRaises(ValueError):
            summary(text.replace("gain_coupled_second_pass=1", "gain_coupled_second_pass=0").replace(
                "IDIR trial index=0 slot=0", "IDIR trial index=0 slot=3 gain_coupled=1"))

    def test_gain_coupled_ledger_does_not_conflate_single_slot_trials(self):
        text = report().replace("IDIR trial index=0 slot=0", "IDIR trial index=0 slot=3 gain_coupled=1")
        result = summary(text)
        self.assertEqual(result["trials"]["idir"]["gain_coupled_attempts"], 1)
        self.assertEqual(result["trials"]["idir"]["gain_coupled_accepted"], 1)
        self.assertEqual(result["trials"]["idir"]["gain_coupled_measured"], 1)
        self.assertEqual(result["trials"]["idir"]["gain_coupled_admissible"], 1)
        self.assertEqual(result["trials"]["idir"]["gain_coupled_elapsed_us"], 200)
        with self.assertRaises(ValueError):
            summary(text.replace("slot=3 gain_coupled=1", "slot=0 gain_coupled=1"))
        with self.assertRaises(ValueError):
            summary(text.replace("gain_coupled=1", "gain_coupled=2"))

    def test_seed_domain_frontier_excludes_unsafe_and_keeps_tradeoffs(self):
        text = report().replace("phase=seed index=1 domain=0 loss=1 raw_pct=2",
                                "phase=seed index=1 domain=0 loss=1 raw_pct=15").replace(
                                    "phase=seed index=2 domain=1 loss=1 raw_pct=2",
                                    "phase=seed index=2 domain=1 loss=1 raw_pct=20").replace(
                                    "phase=seed index=0 domain=0 loss=1 raw_pct=2",
                                    "phase=seed index=0 domain=0 loss=1 raw_pct=99")
        frontier = summary(text)["seed_domain_frontier"]
        self.assertEqual(frontier["comparable_admissible"], 7)
        self.assertEqual([x["index"] for x in frontier["frontier"]], [1, 2])
        self.assertEqual(frontier["best_measured_seed_by_domain"]["Tonal"]["index"], 1)
        self.assertEqual(frontier["best_measured_seed_by_domain"]["Dynamics"]["index"], 2)
        self.assertEqual(frontier["rejected_measurements"][0]["index"], 0)
        self.assertAlmostEqual(frontier["frontier"][0]["peak_headroom_db"], 0.9151498112)
        self.assertFalse(frontier["authorizes_product_apply"])

    def test_domain_opportunities_do_not_promote_unsafe_or_missing_trials(self):
        text = report().replace(
            "phase=seed index=0 domain=0 loss=1 raw_pct=2",
            "phase=seed index=0 domain=0 loss=1 raw_pct=99").replace(
            "phase=idir index=2 domain=0 loss=1 raw_pct=2",
            "phase=idir index=2 domain=0 loss=1 raw_pct=30").replace(
            "phase=seed index=1 domain=0 loss=1 raw_pct=2",
            "phase=seed index=1 domain=0 loss=nan raw_pct=nan")
        value = summary(text)["domain_opportunity_evidence"]
        tonal = value["domains"]["Tonal"]
        self.assertEqual(tonal["comparable_admissible"], 12)
        self.assertEqual(tonal["improving_over_fixed"], 12)
        self.assertEqual(tonal["best_measured"], dict(phase="idir", index=2, raw_pct=30))
        self.assertEqual(tonal["best_minus_final_pp"], 10)
        self.assertEqual(value["domains"]["Dynamics"]["best_minus_final_pp"], -18)
        self.assertFalse(value["authorizes_product_apply"])
        negative = summary(report(False))["domain_opportunity_evidence"]["domains"]["Tonal"]
        self.assertIsNone(negative["final_raw_pct"])
        self.assertIsNone(negative["best_minus_final_pp"])

    def test_seed_frontier_never_imputes_missing_domain(self):
        text = report().replace("phase=seed index=1 domain=0 loss=1 raw_pct=2",
                                "phase=seed index=1 domain=0 loss=nan raw_pct=nan")
        value = summary(text)["seed_domain_frontier"]
        self.assertEqual(value["comparable_admissible"], 6)
        self.assertNotIn(1, [x["index"] for x in value["frontier"]])

    def test_seed_family_evidence_preserves_budget_exclusion_and_rejection(self):
        value = summary(report())["seed_families"]
        self.assertEqual(value[0]["family"]["tonal"], 1)
        self.assertIsNone(value[0]["balanced_target"])
        self.assertFalse(value[0]["protected_pass"])
        self.assertEqual(value[8]["disposition"], "budget-excluded")
        self.assertNotIn("admissible", value[8])
        for malformed in (
            report().replace("seed index=0 disposition=0", "seed index=0 disposition=3"),
            report().replace("seed index=8 disposition=3", "seed index=8 disposition=0"),
            report().replace("gain_fraction=1", "gain_fraction=2"),
        ):
            with self.assertRaises(ValueError):
                summary(malformed)

    def test_unsafe_admission_is_rejected(self):
        with self.assertRaises(ValueError):
            summary(report().replace("index=0 measured=1 admissible=0", "index=0 measured=1 admissible=1"))

    def test_duplicate_trial_is_rejected(self):
        with self.assertRaises(ValueError):
            summary(report().replace("seed trial index=1", "seed trial index=0"))

    def test_independent_gate_is_required(self):
        with self.assertRaises(ValueError):
            summary(report().replace("independent_ticket=1", "independent_ticket=0"))

    def test_malformed_budget_is_rejected(self):
        with self.assertRaises(ValueError):
            summary(report().replace("total_attempts=15", "total_attempts=16"))

    def test_incomplete_execution_is_rejected(self):
        with self.assertRaises(ValueError):
            summary(report().replace("phase=4", "phase=3"))

    def test_raw_negative_proximity_not_clipped(self):
        result = summary(report().replace("raw_pct=20", "raw_pct=-10"))
        self.assertEqual(result["fresh_proximity"]["complete_total_pct"], -10)

    def test_inconsistent_total_is_rejected(self):
        with self.assertRaises(ValueError):
            summary(report().replace("role=fresh completeness=0 raw_pct=20", "role=fresh completeness=0 raw_pct=25"))

    def test_missing_publication_guard_is_rejected(self):
        with self.assertRaises(ValueError):
            summary(report().replace("live project unchanged", "published"))

    def test_unavailable_domain_is_not_zero(self):
        text = report().replace(
            "role=fresh domain=0 requested=1 available=1 raw_pct=20 coverage=1 reason=0",
            "role=fresh domain=0 requested=1 available=0 raw_pct=nan coverage=0.4 reason=4").replace(
            "role=fresh completeness=0 raw_pct=20 structural_coverage=1",
            "role=fresh completeness=1 raw_pct=20 structural_coverage=0.75")
        result = summary(text)
        self.assertIsNone(result["fresh_proximity"]["complete_total_pct"])
        self.assertIsNone(result["fresh_proximity"]["domains"]["Tonal"]["raw_pct"])


if __name__ == "__main__":
    unittest.main()
