import io
import tempfile
import unittest
import json
from unittest.mock import patch
from pathlib import Path
import wave
import zipfile
from l3_public_music_corpus import RATE, SECONDS, wav_excerpt, zip_wav, extract_metrics, PAIRS, attest_outcome, run_cases, attest_configuration, fixed_support_evidence, verify_original, digest, idir_execution_evidence, common_excerpt_frames, MIN_REFERENCE_GRADE_SECONDS, pair_pcm_evidence, idir_context_evidence, attempt_accounting, classify_native_failure

from l3_public_music_endpoints import fixed_scores, observed_endpoint, phase_timing, summarize
from l3_public_music_corpus import ENDPOINT_PAIRS
from l3_product_music_endpoints import parse_actual, compare_diagnostic


CONFIG = ("Canonical music policy bounded_input_gain_hypotheses=0 standalone_role_coverage=0 finer_second_pass=0 "
          "gain_coupled_second_pass=0 refine_active_input_gain=0 fixed_headroom_gain_hypotheses=0 "
          "joint_headroom_gain_hypothesis=0 reserve_second_pass=0 robust_tonal_refit=0 adaptive_dynamics=0 tonal_geometry=0\n"
          "Canonical music configuration global=1 tonal=1 dynamics=1 stereo=1 loudness=1 ceiling_db_tp=0\n"
          "Canonical music begin Fs=44100 slots=6 P2=absent total_cap=16 seed_cap=8 refinement_cap=7 fresh_cap=1 complement_cap=0 repair_cap=0 tonal_gain_cap=0\n"
          "Canonical music concurrency requested_seed_lanes=1 dependent_idir_lanes=1\n")


class CorpusTests(unittest.TestCase):
    def test_selected_cross_genre_never_contacts_albumdb(self):
        from l3_public_music_corpus import prepare
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            with patch("l3_public_music_albumdb.prepare_masters") as album, patch(
                    "l3_public_music_corpus.acquire", side_effect=OSError("offline")) as fetch:
                sources, errors = prepare(root / "cache", root / "wav", "ffmpeg",
                                          selected=("origami", "eyes"))
                album.assert_not_called()
                self.assertEqual(fetch.call_count, 2)
                self.assertEqual(sources, {})
                self.assertEqual(set(errors), {"origami", "eyes"})
            with self.assertRaises(ValueError):
                prepare(root / "cache", root / "wav", "ffmpeg", selected=("unknown",))

    def test_acquire_retries_only_transient_transport_errors(self):
        from urllib.error import HTTPError
        from l3_public_music_corpus import acquire
        import hashlib
        payload = b"exact lossless fixture"
        expected = hashlib.sha256(payload).hexdigest()
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "original.zip"
            url = "https://example.invalid/original.zip"
            transient = HTTPError(url, 504, "Gateway Time-out", {}, None)
            with patch("l3_public_music_corpus.urlopen", side_effect=[transient, io.BytesIO(payload)]) as fetch, patch("l3_public_music_corpus.time.sleep") as sleep:
                acquire(path, url, "sha256", expected)
                self.assertEqual(fetch.call_count, 2)
                sleep.assert_called_once_with(5)
                self.assertEqual(path.read_bytes(), payload)
            path.unlink()
            with patch("l3_public_music_corpus.urlopen", return_value=io.BytesIO(b"wrong")) as fetch, patch("l3_public_music_corpus.time.sleep") as sleep:
                with self.assertRaisesRegex(ValueError, "checksum"):
                    acquire(path, url, "sha256", expected)
                self.assertEqual(fetch.call_count, 1)
                sleep.assert_not_called()
            self.assertFalse(path.exists())
            self.assertFalse(path.with_suffix(".zip.part").exists())
            with patch("l3_public_music_corpus.urlopen", side_effect=HTTPError(url, 404, "Not Found", {}, None)) as fetch:
                with self.assertRaises(HTTPError):
                    acquire(path, url, "sha256", expected)
                self.assertEqual(fetch.call_count, 1)

    def test_actual_product_endpoint_requires_independent_m13(self):
        sha = 'a' * 64
        base = ('Canonical Product endpoint configuration total=100 tonal=100 dynamics=100 stereo=100 loudness=100 ceiling_db_tp=0\n'
                'PASS   : Example::nativeMeasuredWinnerUsesRealQtM12AndM13(44k1)\n')
        report = base + (f'PROCESSED native PCM SHA256: {sha}\n'
                         'Canonical actual numerical: 27 bindings, proximity, M16, protected and stereo PASS\n'
                         f'Canonical Product endpoint actual pcm={sha} scores=4,-2,unavailable,12,8\n'
                         'Canonical Product endpoint outcome=actual_numerical_pass\n')
        actual = parse_actual(report)
        self.assertEqual(actual['actual_scores_pct']['Tonal'], -2)
        self.assertIsNone(actual['actual_simultaneous_min_pct'])
        self.assertIsNone(actual['actual_scores_pct']['Dynamics'])
        self.assertEqual(parse_actual(base + 'Canonical Product endpoint outcome=no_qualified_candidate')['actual_scores_pct'], {})
        with self.assertRaises(ValueError):
            parse_actual(report.replace('stereo PASS', 'stereo FAIL'))
        with self.assertRaises(ValueError):
            parse_actual(report.replace('outcome=actual_numerical_pass', 'outcome=no_qualified_candidate'))
        comparison = compare_diagnostic(actual, dict(harness_pass=True, outcome='qualified_diagnostic_candidate',
                                         scores={'fresh': {'0': 3, '1': 8}}))
        self.assertEqual(comparison['actual_minus_diagnostic_pp']['Tonal'], -5)
        self.assertIsNone(comparison['actual_minus_diagnostic_pp']['Dynamics'])
        self.assertFalse(comparison['authorizes_numerical_parity'])

    def test_observed_endpoint_is_not_a_composite_candidate(self):
        report = '\n'.join([
            'Canonical music observed endpoint admissible=3 complete=2 simultaneous_min_pct=-5',
            *[f'Canonical music observed endpoint domain={i} independent_max_pct={a} simultaneous_pct={b}'
              for i, (a, b) in enumerate(zip((70, 60, 30, 95), (9, -5, 15, 20)))],
            'Canonical music phase timing seed_wall_us=100 seed_lane_work_us=150 idir_wall_us=-1',
            'Canonical music proximity role=fixed domain=0 available=1 raw_pct=-12',
            'Canonical music proximity role=fixed domain=1 available=0 raw_pct=nan',
        ])
        value = observed_endpoint(report)
        self.assertEqual(value['simultaneous_min_pct'], -5)
        self.assertEqual(value['independent_max_pct']['3'], 95)
        self.assertEqual(value['simultaneous_scores_pct']['3'], 20)
        self.assertIsNone(observed_endpoint('historical report'))
        self.assertEqual(fixed_scores(report), {'0': -12, '1': None})
        self.assertEqual(phase_timing(report), dict(seed_wall_us=100, seed_lane_work_us=150, idir_wall_us=None))
        with self.assertRaises(ValueError):
            observed_endpoint(report.replace('simultaneous_min_pct=-5', 'simultaneous_min_pct=30'))
        with self.assertRaises(ValueError):
            observed_endpoint(report.replace('complete=2', 'complete=0'))

    def test_summary_excludes_unqualified_scores_and_counts_correlated_pairs(self):
        rows = [dict(id='a-b', source='a', reference='b', category='same album', harness_pass=True,
                     outcome='qualified_diagnostic_candidate', candidate_ready=True,
                     scores={'fresh': {'0': -4, '1': 2, '2': 40, '3': 55, 'total': 10}}),
                dict(id='b-a', source='b', reference='a', category='same album reversed', harness_pass=False,
                     outcome='native_harness_failed', candidate_ready=True,
                     scores={'fresh': {'0': 90, '1': 90, '2': 90, '3': 90, 'total': 90}})]
        result = summarize(dict(schema='rgsml.public-corpus/1', diagnostic_only=True, cases=rows))
        self.assertEqual(result['directional_cases'], 2)
        self.assertEqual(result['unique_sources'], 2)
        self.assertEqual(result['fresh_score_statistics_pct']['Tonal']['median'], -4)
        self.assertEqual(result['fresh_all_four_above_50_count'], 0)
        self.assertEqual(len(ENDPOINT_PAIRS), 2 * len(PAIRS))
        self.assertEqual({(s, r) for _, s, r, _ in ENDPOINT_PAIRS[len(PAIRS):]},
                         {(r, s) for _, s, r, _ in PAIRS})

    def test_idir_actual_trials_not_inferred_from_policy(self):
        # Compact projection of the native CI133 owner ledger grammar.
        report = "\n".join([
            "Canonical music result ready=1 idir_trials=4 total_attempts=13",
            *[f"Canonical music IDIR trial index={i} slot=2 measured=1 admissible=1 accepted={int(i==2)} elapsed_us=100 gain_coupled=0 pass_index={i//2}"
              for i in range(4)],
            "Canonical music IDIR summary passes=2 stop=2 accepted=1",
        ])
        self.assertEqual(idir_execution_evidence(report),
                         dict(attempts=4, accepted=1, measured=4, gain_coupled=0,
                              gain_coupled_measured=0, passes=2, pass_attempts=[2, 2], stop=2))
        self.assertIsNone(idir_execution_evidence("no search"))
        for bad in (report.replace("idir_trials=4", "idir_trials=3"),
                    report.replace("stop=2 accepted=1", "stop=2 accepted=2"),
                    report.replace("admissible=1 accepted=1", "admissible=0 accepted=1"),
                    report.replace("gain_coupled=0 pass_index=0", "gain_coupled=1 pass_index=0"),
                    report.replace("passes=2 stop=2", "passes=1 stop=2"),
                    report.replace("passes=2 stop=2", "passes=2 stop=0")):
            with self.assertRaises(ValueError):
                idir_execution_evidence(bad)

    def test_idir_context_distinguishes_gain_only_from_joint_refinement(self):
        # Native CI134 cross-genre graph: only Input Gain active.
        sha = "a" * 64
        report = "\n".join([
            f"Canonical music IDIR start role=seed sha256={sha} active_mask=1 input_gain_db=-1.8265024968930827",
            f"Canonical music winner graph role=seed sha256={sha}",
            "Canonical music IDIR trial index=0 slot=0 gain_coupled=0",
            f"Canonical music IDIR graph index=0 center={sha} trial={'b'*64}",
            "Canonical music IDIR eligibility slot_mask=1 coupled_proposed=0 coupled_dispatched=0",
        ])
        evidence = idir_context_evidence(report)
        self.assertTrue(evidence["input_gain_active"])
        self.assertEqual(evidence["other_active_slots"], [])
        self.assertEqual(evidence["coupled_dispatched"], 0)
        self.assertIsNone(idir_context_evidence("no search"))
        for bad in (report.replace("slot_mask=1", "slot_mask=3"),
                    report.replace("slot=0", "slot=1"),
                    report.replace("gain_coupled=0", "gain_coupled=1"),
                    report.replace("center=" + sha, "center=" + "c"*64),
                    report.replace("input_gain_db=-1.8265024968930827", "input_gain_db=nan")):
            with self.assertRaises(ValueError):
                idir_context_evidence(bad)

    def test_original_sha256_pinned_independently_of_excerpt(self):
        with tempfile.TemporaryDirectory() as d:
            original = Path(d) / "original.oga"
            original.write_bytes(b"lossless-source")
            expected = digest(original)
            self.assertEqual(verify_original(original, expected), expected)
            original.write_bytes(b"different-source")
            with self.assertRaises(ValueError):
                verify_original(original, expected)

    def test_failed_fixed_retains_binding_coverage_without_scores(self):
        report = "\n".join([
            "Canonical music proximity role=fixed domain=1 requested=1 available=0 raw_pct=nan coverage=0.5999 reason=4",
            "Canonical fixed support target_status=4",
            "Canonical fixed support binding=rgsml.reference-match.binding.dynamics.d02 configured=1 paired=0 candidate=0 support_sum=0",
        ])
        evidence = fixed_support_evidence(report)
        self.assertEqual(evidence["target_status"], 4)
        self.assertFalse(evidence["domains"]["1"]["available"])
        self.assertEqual(evidence["bindings"]["rgsml.reference-match.binding.dynamics.d02"]["paired"], 0)
        self.assertEqual(extract_metrics(report), {})

    def test_ci135_fixed_support_rejection_is_not_a_measured_negative(self):
        report = "\n".join([
            "Canonical fixed support target_status=4",
            "Canonical music phase=2 originals_ms=7541 fixed_ms=3619 search_ms=0",
            "Canonical music proximity role=fixed domain=1 requested=1 available=0 raw_pct=nan coverage=0.595073891626 reason=4",
            "FAIL! Canonical music diagnostic unavailable; not a measured negative outcome",
        ])
        self.assertEqual(classify_native_failure(report, fixed_support_evidence(report)), "native_support_unavailable")
        for changed in (report.replace("target_status=4", "target_status=0"),
                        report.replace("search_ms=0", "search_ms=1"),
                        report.replace("available=0", "available=1"),
                        report + "\nCanonical music result ready=0"):
            self.assertEqual(classify_native_failure(changed, fixed_support_evidence(changed)), "native_harness_failed")
        self.assertEqual(extract_metrics(report), {})

    def test_native_attempt_budget_reconciliation(self):
        row = ("Canonical music result ready=1 seed_trials=8 complement_trials=0 repair_trials=0 "
               "tonal_gain_trials=0 idir_trials=2 qualification_attempts=10 fresh_attempts=1 total_attempts=11")
        config = attest_configuration(CONFIG)
        self.assertEqual(attempt_accounting(row, config)["total_attempts"], 11)
        self.assertIsNone(attempt_accounting("no search", config))
        for bad in (row + "\n" + row, row.replace("seed_trials=8", "seed_trials=9"),
                    row.replace("idir_trials=2", "idir_trials=-1"),
                    row.replace("complement_trials=0", "complement_trials=1"),
                    row.replace("qualification_attempts=10", "qualification_attempts=9"),
                    row.replace("fresh_attempts=1 total_attempts=11", "fresh_attempts=0 total_attempts=10"),
                    row.replace("total_attempts=11", "total_attempts=17")):
            with self.assertRaises(ValueError):
                attempt_accounting(bad, config)

    def test_native_configuration_is_attested_not_assumed(self):
        self.assertEqual(attest_configuration(CONFIG)["amount"], [1]*5)
        for bad in (CONFIG.replace("global=1", "global=0.8"),
                    CONFIG.replace("P2=absent", "P2=protected"),
                    CONFIG.replace("total_cap=16", "total_cap=32"),
                    CONFIG.replace("complement_cap=0", "complement_cap=2"),
                    CONFIG.replace("repair_cap=0", "repair_cap=2"),
                    CONFIG.replace("tonal_gain_cap=0", "tonal_gain_cap=2"),
                    CONFIG.replace("adaptive_dynamics=0", "adaptive_dynamics=1"),
                    CONFIG.replace("gain_coupled_second_pass=0", "gain_coupled_second_pass=1"),
                    CONFIG.replace("requested_seed_lanes=1", "requested_seed_lanes=2"),
                    CONFIG + CONFIG):
            with self.assertRaises(ValueError):
                attest_configuration(bad)

    def test_coupled_policy_is_explicit_and_isolated(self):
        coupled = CONFIG
        for key in ("finer_second_pass", "gain_coupled_second_pass", "refine_active_input_gain"):
            coupled = coupled.replace(key + "=0", key + "=1")
        self.assertEqual(attest_configuration(coupled, "coupled")["idir_mode"], "coupled")
        with self.assertRaises(ValueError):
            attest_configuration(coupled)
        with self.assertRaises(ValueError):
            attest_configuration(CONFIG, "coupled")
        with self.assertRaises(ValueError):
            attest_configuration(coupled.replace("reserve_second_pass=0", "reserve_second_pass=1"), "coupled")
        with self.assertRaises(ValueError):
            attest_configuration(CONFIG, "unsupported")

    def test_native_concurrency_outcome_does_not_duplicate_configuration(self):
        # Both rows are present in the successful native CI134 cross-genre report.
        outcome = "Canonical music concurrency outcome parallel_requested=0 companion_completed=0 serial_fallbacks=0\n"
        self.assertEqual(attest_configuration(CONFIG + outcome)["seed_lanes"], 1)
        with self.assertRaises(ValueError):
            attest_configuration(CONFIG + "Canonical music concurrency requested_seed_lanes=1 dependent_idir_lanes=1\n" + outcome)
        with self.assertRaises(ValueError):
            attest_configuration(CONFIG.replace("requested_seed_lanes=1", "requested_seed_lanes=2") + outcome)

    def test_excerpt_duration_allows_reference_grade_lra(self):
        # A duration budget is necessary, not sufficient, for D02.
        self.assertGreaterEqual(SECONDS, 120)

    def test_common_duration_is_bounded_and_never_extends_source(self):
        self.assertEqual(common_excerpt_frames(RATE * 90, RATE * 110), RATE * 90)
        self.assertEqual(common_excerpt_frames(RATE * 150, RATE * 130), RATE * SECONDS)
        self.assertEqual(common_excerpt_frames(RATE * 60, RATE * 70), RATE * MIN_REFERENCE_GRADE_SECONDS)
        with self.assertRaisesRegex(ValueError, "insufficient common source duration"):
            common_excerpt_frames(RATE * 59, RATE * 100)

    def test_explicit_pcm_excerpt_preserves_exact_frame_count(self):
        buf = io.BytesIO()
        frame = b"\x01\x00\x02\x00"
        with wave.open(buf, "wb") as w:
            w.setparams((2, 2, RATE, 0, "NONE", "not compressed"))
            w.writeframes(frame * 12)
        buf.seek(0)
        with tempfile.TemporaryDirectory() as d:
            path = Path(d) / "short.wav"
            wav_excerpt(buf, path, offset=2, frames=7)
            with wave.open(str(path), "rb") as w:
                self.assertEqual(w.getnframes(), 7)
                self.assertEqual(w.readframes(7), frame * 7)
            buf.seek(0)
            with self.assertRaises(ValueError):
                wav_excerpt(buf, path, offset=2, frames=11)

    def test_pair_pcm_provenance_rejects_mismatch_and_changed_bytes(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            sources = {}
            def make(name, frames):
                path = root / (name + ".wav")
                with wave.open(str(path), "wb") as w:
                    w.setparams((2, 2, RATE, 0, "NONE", "not compressed"))
                    w.writeframes(b"\x01\x00\x02\x00" * frames)
                sources[name] = dict(sha256=digest(path), excerpt_frames=frames)
                return path
            with patch("l3_public_music_corpus.MIN_REFERENCE_GRADE_SECONDS", 0):
                make("a", 9)
                b = make("b", 9)
                self.assertEqual(pair_pcm_evidence(root, sources, "a", "b")["frames"], 9)
                b.write_bytes(b.read_bytes() + b"changed")
                with self.assertRaisesRegex(ValueError, "provenance mismatch"):
                    pair_pcm_evidence(root, sources, "a", "b")
                make("b", 8)
                with self.assertRaisesRegex(ValueError, "physical duration"):
                    pair_pcm_evidence(root, sources, "a", "b")

    def test_exact_pcm_excerpt(self):
        buf = io.BytesIO()
        frame = b"\x01\x00\x02\x00"
        with wave.open(buf, "wb") as w:
            w.setparams((2, 2, RATE, 0, "NONE", "not compressed"))
            w.writeframes(frame * (RATE * SECONDS + 3))
        buf.seek(0)
        with tempfile.TemporaryDirectory() as d:
            path = Path(d) / "excerpt.wav"
            wav_excerpt(buf, path, 3)
            with wave.open(str(path), "rb") as w:
                self.assertEqual(w.getnframes(), RATE * SECONDS)
                self.assertEqual(w.readframes(1), frame)

    def test_short_wav_fails(self):
        buf = io.BytesIO()
        with wave.open(buf, "wb") as w:
            w.setparams((2, 2, RATE, 0, "NONE", "not compressed"))
            w.writeframes(b"\x00" * 4)
        buf.seek(0)
        with tempfile.TemporaryDirectory() as d:
            with self.assertRaises(ValueError):
                wav_excerpt(buf, Path(d) / "bad.wav")

    def test_archive_member_must_be_unique(self):
        buf = io.BytesIO()
        with zipfile.ZipFile(buf, "w") as z:
            z.writestr("a/a.wav", b"a")
            z.writestr("b/a.wav", b"b")
        with zipfile.ZipFile(buf) as z:
            with self.assertRaises(ValueError):
                zip_wav(z, "a.wav")

    def test_missing_source_is_reported_without_hiding_other_pairs(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            exe = root / "fake-exe"
            exe.write_bytes(b"fixture")
            reports = root / "reports"
            pairs = (("missing", "a", "b", "fixture"), ("available", "c", "d", "fixture"))
            ending = ("Canonical music fixed already satisfies=1\n"
                      "Canonical music completed: diagnostic only, live project unchanged\n"
                      "PASS   : Example::nativeMeasuredWinnerUsesRealQtM12AndM13(44k1)\n")
            def fake_run(args, **kwargs):
                Path(args[-1].removesuffix(",txt")).write_text(CONFIG + ending, encoding="utf-8")
                return type("Exit", (), {"returncode": 0})()
            with patch("l3_public_music_corpus.PAIRS", pairs), patch("l3_public_music_corpus.pair_pcm_evidence", return_value={}), patch("l3_public_music_corpus.subprocess.run", side_effect=fake_run):
                ok = run_cases(exe, root, reports, {"c":{}, "d":{}}, {"albumdb":"download failed"})
            self.assertFalse(ok)
            manifest = json.loads((reports / "manifest.json").read_text(encoding="utf-8"))
            self.assertEqual(manifest["cases"][0]["outcome"], "acquisition_failed")
            self.assertEqual(manifest["cases"][1]["outcome"], "fixed_already_satisfies")
            self.assertTrue(manifest["cases"][1]["harness_pass"])

    def test_terminal_attestation_is_not_a_quality_floor(self):
        ending = ("Canonical music completed: diagnostic only, live project unchanged\n"
                  "PASS   : Example::nativeMeasuredWinnerUsesRealQtM12AndM13(44k1)\n")
        fixed = "Canonical music fixed already satisfies=1\n" + ending
        self.assertEqual(attest_outcome(fixed)["outcome"], "fixed_already_satisfies")
        negative = ("Canonical music fixed already satisfies=0\n"
                    "Canonical music result ready=0 cancelled=0 total_attempts=16\n" + ending)
        self.assertEqual(attest_outcome(negative)["outcome"], "no_qualified_candidate")
        for bad in (negative + "Maximum amount of warnings exceeded",
                    negative + ending,
                    negative.replace("ready=0", "ready=1"), negative.replace("cancelled=0", "cancelled=1")):
            with self.assertRaises(ValueError):
                attest_outcome(bad)

    def test_fresh_identity_and_conformance_required(self):
        sha = "a" * 64
        report = "\n".join([
            "Canonical music fixed already satisfies=0",
            "Canonical music result ready=1 cancelled=0 total_attempts=12",
            "Canonical music fresh conformance context=1 independent_ticket=1 safety=1 bindings=1 proximity=1",
            "Canonical music winner graph role=selected sha256=" + sha,
            "Canonical music winner graph role=fresh sha256=" + sha,
            *[f"Canonical music proximity role=fresh domain={d} raw_pct={v}"
              for d,v in enumerate((-1, 0, 3, 10))],
            "Canonical music total role=fresh raw_pct=3",
            "Canonical music completed: diagnostic only, live project unchanged",
            "PASS   : Example::nativeMeasuredWinnerUsesRealQtM12AndM13(44k1)",
        ])
        self.assertEqual(attest_outcome(report)["scores"]["fresh"]["0"], -1)
        self.assertTrue(attest_outcome(report)["candidate_ready"])
        self.assertEqual(attest_outcome(report)["minimum_four_domains_pct"], -1)
        self.assertFalse(attest_outcome(report)["all_four_above_50_pct"])
        unavailable = report.replace("domain=0 raw_pct=-1", "domain=0 raw_pct=nan")
        self.assertIsNone(attest_outcome(unavailable)["minimum_four_domains_pct"])
        self.assertIsNone(attest_outcome(unavailable)["all_four_above_50_pct"])
        with self.assertRaises(ValueError):
            attest_outcome(report + "\nCanonical music winner graph role=fresh sha256=" + sha)
        with self.assertRaises(ValueError):
            attest_outcome(report + "\nCanonical music proximity role=fresh domain=0 raw_pct=99")
        negative = report.replace("ready=1", "ready=0")
        self.assertEqual(attest_outcome(negative)["scores"], {})
        self.assertEqual(attest_outcome(negative)["unqualified_observations"]["fresh"]["0"], -1)
        with self.assertRaises(ValueError):
            attest_outcome(report.replace("role=fresh sha256=" + sha, "role=fresh sha256=" + "b"*64))
        with self.assertRaises(ValueError):
            attest_outcome(report.replace("safety=1", "safety=0"))

    def test_scores_keep_negative_and_missing(self):
        report = "\n".join([
            "Canonical music proximity role=selected domain=0 raw_pct=-2.5",
            "Canonical music proximity role=selected domain=1 raw_pct=nan",
            "Canonical music total role=fresh raw_pct=3",
            "Canonical music proximity role=fixed domain=2 raw_pct=80",
        ])
        self.assertEqual(extract_metrics(report), {"selected":{"0":-2.5,"1":None},"fresh":{"total":3.0}})
        self.assertEqual(extract_metrics("no candidate"), {})
        self.assertEqual(len({case[0] for case in PAIRS}), len(PAIRS))


if __name__ == "__main__":
    unittest.main()
