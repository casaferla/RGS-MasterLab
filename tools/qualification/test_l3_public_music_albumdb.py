import io
import unittest
from unittest.mock import patch
import wave
import zipfile

from l3_public_music_albumdb import select_masters
from l3_public_music_corpus import RATE


def wav_bytes(frames, channels=2, rate=RATE, width=2):
    target = io.BytesIO()
    with wave.open(target, "wb") as w:
        w.setparams((channels, width, rate, 0, "NONE", "not compressed"))
        w.writeframes(b"\0" * (frames * channels * width))
    return target.getvalue()


class FullAlbumDBTests(unittest.TestCase):
    def test_selects_distinct_full_stereo_masters_in_name_order(self):
        target = io.BytesIO()
        with zipfile.ZipFile(target, "w") as archive:
            for name, frames, channels, rate in (
                ("z.wav", RATE, 2, RATE), ("b.wav", RATE, 2, RATE),
                ("a.wav", RATE, 2, RATE), ("0-short.wav", RATE-1, 2, RATE),
                ("0-mono.wav", RATE, 1, RATE), ("0-rate.wav", RATE, 2, 48000),
                ("__MACOSX/0.wav", RATE, 2, RATE), (".hidden.wav", RATE, 2, RATE)):
                archive.writestr(name, wav_bytes(frames, channels, rate))
        with zipfile.ZipFile(target) as archive, patch("l3_public_music_albumdb.SECONDS", 1):
            actual = select_masters(archive, count=2)
            self.assertEqual([(i.filename, n) for i,n in actual], [("a.wav", RATE), ("b.wav", RATE)])

    def test_insufficient_full_masters_is_not_silently_qualified(self):
        target = io.BytesIO()
        with zipfile.ZipFile(target, "w") as archive:
            archive.writestr("a.wav", wav_bytes(RATE-1))
            archive.writestr("b.wav", wav_bytes(RATE))
        with zipfile.ZipFile(target) as archive, patch("l3_public_music_albumdb.SECONDS", 1):
            with self.assertRaisesRegex(ValueError, "not enough physically adequate"):
                select_masters(archive, count=2)

    def test_duplicate_archive_entry_names_are_rejected(self):
        import warnings
        target = io.BytesIO()
        with zipfile.ZipFile(target, "w") as archive, warnings.catch_warnings():
            warnings.simplefilter("ignore", UserWarning)
            archive.writestr("a.wav", wav_bytes(RATE))
            archive.writestr("a.wav", wav_bytes(RATE))
        with zipfile.ZipFile(target) as archive, patch("l3_public_music_albumdb.SECONDS", 1):
            with self.assertRaisesRegex(ValueError, "ambiguous"):
                select_masters(archive, count=1)


if __name__ == "__main__":
    unittest.main()
