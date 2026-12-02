import io
import tempfile
import unittest
from pathlib import Path
import wave
import zipfile
from l3_public_music_corpus import RATE, SECONDS, wav_excerpt, zip_wav, extract_metrics, PAIRS


class CorpusTests(unittest.TestCase):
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
