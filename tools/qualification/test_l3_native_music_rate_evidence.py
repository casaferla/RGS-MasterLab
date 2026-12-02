import copy
import tempfile
import unittest
from pathlib import Path

from l3_music_replay_provenance import EXPECTED, sha256_file
from l3_native_music_rate_evidence import REQUIRED, TAGS, verify_inputs, verify_report
from l3_native_music_rate_fixture import wav_geometry
from test_l3_native_music_rate_fixture import write_wav


def report(rate=48000, frames=480, protected=False):
    lines = ["PASS   : ProjectSessionTest::nativeMeasuredWinnerUsesRealQtM12AndM13(" + TAGS[rate] + ")",
             "Totals: 3 passed, 0 failed, 0 skipped, 0 blacklisted, 1ms"]
    lines += ["QINFO  : ProjectSessionTest::nativeMeasuredWinnerUsesRealQtM12AndM13: " + marker
              for marker in REQUIRED]
    if protected:
        lines += ["Canonical ViewModel protected P2: actual start/Apply/M13/Undo/Redo/fine tuning/archive, terminal unchanged",
                  "Canonical ViewModel export SRC: native complete SOURCE and OUTPUT EOS"]
    lines += [f"Canonical ViewModel Apply native Fs={rate} channels=2 frames={frames} PCM SHA256=" + "a" * 64]
    return "\n".join(lines)


class EvidenceTests(unittest.TestCase):
    def test_exact_native_rows(self):
        for rate in TAGS:
            result = verify_report(report(rate, rate), rate, rate)
            self.assertEqual(result["rate"], rate)
            self.assertEqual(result["frames"], rate)
            self.assertFalse(result["protected_p2"])

    def test_missing_and_duplicate_each_marker(self):
        full = report()
        for marker in REQUIRED:
            with self.subTest(marker=marker):
                with self.assertRaises(ValueError):
                    verify_report(full.replace(marker, "absent"), 48000, 480)
                with self.assertRaises(ValueError):
                    verify_report(full + "\n" + marker, 48000, 480)

    def test_failed_or_wrong_row_is_not_qualification(self):
        full = report()
        for invalid in (full.replace("(48k)", "(44k1)"),
                        full.replace("0 failed", "1 failed"),
                        full + "\nFAIL! : failure",
                        full + "\nMaximum amount of warnings exceeded"):
            with self.assertRaises(ValueError):
                verify_report(invalid, 48000, 480)

    def test_wrong_pcm_geometry_or_duplicate_digest(self):
        full = report()
        for invalid in (full.replace("channels=2", "channels=1"),
                        full.replace("frames=480", "frames=481"),
                        full.replace("Fs=48000", "Fs=44100"),
                        full + "\n" + full.splitlines()[-1]):
            with self.assertRaises(ValueError):
                verify_report(invalid, 48000, 480)

    def test_protected_requires_both_additional_markers(self):
        self.assertTrue(verify_report(report(protected=True), 48000, 480, True)["protected_p2"])
        with self.assertRaises(ValueError):
            verify_report(report(), 48000, 480, True)
        with self.assertRaises(ValueError):
            verify_report(report(protected=True).replace("native complete SOURCE", "missing"), 48000, 480, True)

    def test_manifest_binds_exact_files_and_geometry(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            p, r = root / "p.wav", root / "r.wav"
            write_wav(p, rate=48000, frames=480)
            write_wav(r, rate=48000, frames=481)
            m = {"schema": "rgsml.native-music-rate-fixture/1", "target_rate": 48000, "converter_sha256": "c" * 64, "roles": {}}
            for role, path in (("prepared", p), ("reference", r)):
                m["roles"][role] = {"original_sha256": EXPECTED[role],
                                    "derived_sha256": sha256_file(path),
                                    "derived_geometry": wav_geometry(path)}
            self.assertEqual(verify_inputs(m, p, r, 48000), 480)
            with self.assertRaises(ValueError):
                verify_inputs(m, r, p, 48000)
            with self.assertRaises(ValueError):
                verify_inputs(m, p, p, 48000)
            invalid_converter = copy.deepcopy(m)
            invalid_converter["converter_sha256"] = "unknown"
            with self.assertRaises(ValueError):
                verify_inputs(invalid_converter, p, r, 48000)
            broken = copy.deepcopy(m)
            broken["roles"]["prepared"]["original_sha256"] = "0" * 64
            with self.assertRaises(ValueError):
                verify_inputs(broken, p, r, 48000)
            write_wav(p, rate=48000, frames=482)
            with self.assertRaises(ValueError):
                verify_inputs(m, p, r, 48000)


if __name__ == "__main__":
    unittest.main()
