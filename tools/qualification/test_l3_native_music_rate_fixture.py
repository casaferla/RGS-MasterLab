import struct
import tempfile
import unittest
import wave
from pathlib import Path
from unittest.mock import patch

import l3_native_music_rate_fixture as fixture


def write_wav(path, rate=44100, channels=2, frames=441, width=3):
    with wave.open(str(path), "wb") as stream:
        stream.setnchannels(channels)
        stream.setsampwidth(width)
        stream.setframerate(rate)
        stream.writeframes(bytes(frames * channels * width))


class NativeRateFixtureTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.source = self.root / "source.wav"
        write_wav(self.source)

    def test_exact_stereo_geometry(self):
        self.assertEqual(fixture.wav_geometry(self.source),
                         {"rate": 44100, "channels": 2, "bits": 24,
                          "format": "pcm", "frames": 441})

    def test_all_supported_rate_durations(self):
        for rate in fixture.RATES:
            with self.subTest(rate=rate):
                self.assertEqual(fixture.expected_frames(441, 44100, rate), rate // 100)
                self.assertEqual(fixture.expected_frames(rate, rate, 44100), 44100)

    def test_nonintegral_duration(self):
        self.assertEqual(fixture.expected_frames(1, 44100, 48000), 1)
        self.assertEqual(fixture.expected_frames(44101, 44100, 48000), 48001)

    def test_invalid_rate_and_duration(self):
        for args in ((0, 44100, 48000), (1, 22050, 48000), (1, 44100, 12345)):
            with self.subTest(args=args), self.assertRaises(ValueError):
                fixture.expected_frames(*args)

    def test_mono_and_unsupported_rate_rejected(self):
        for kwargs in ({"channels": 1}, {"rate": 22050}):
            with self.subTest(kwargs=kwargs):
                write_wav(self.source, **kwargs)
                with self.assertRaises(ValueError):
                    fixture.wav_geometry(self.source)

    def test_truncation_and_trailing_bytes_rejected(self):
        original = self.source.read_bytes()
        for data in (original[:-1], original + b"x", b"RIFF"):
            self.source.write_bytes(data)
            with self.assertRaises(ValueError):
                fixture.wav_geometry(self.source)

    def test_extensible_pcm_geometry_and_channel_mask(self):
        def extensible(mask, valid_bits, subtype=1):
            fmt = struct.pack("<HHIIHHHHI", 0xFFFE, 2, 44100, 44100 * 6,
                              6, 24, 22, valid_bits, mask)
            fmt += struct.pack("<I", subtype) + bytes.fromhex("00001000800000aa00389b71")
            data = bytes(441 * 6)
            chunks = b"fmt " + struct.pack("<I", len(fmt)) + fmt
            chunks += b"data" + struct.pack("<I", len(data)) + data
            return b"RIFF" + struct.pack("<I", len(chunks) + 4) + b"WAVE" + chunks

        self.source.write_bytes(extensible(3, 24))
        self.assertEqual(fixture.wav_geometry(self.source)["frames"], 441)
        self.source.write_bytes(extensible(0, 20))
        self.assertEqual(fixture.wav_geometry(self.source)["format"], "pcm")
        for mask, bits, subtype in ((4, 24, 1), (3, 0, 1), (3, 25, 1), (3, 24, 6)):
            self.source.write_bytes(extensible(mask, bits, subtype))
            with self.subTest(mask=mask, bits=bits, subtype=subtype), self.assertRaises(ValueError):
                fixture.wav_geometry(self.source)

    def test_corrupt_alignment_rejected(self):
        data = bytearray(self.source.read_bytes())
        struct.pack_into("<H", data, 32, 4)
        self.source.write_bytes(data)
        with self.assertRaises(ValueError):
            fixture.wav_geometry(self.source)

    def test_derived_output_preserves_exact_geometry(self):
        dest = self.root / "derived.wav"
        geometry = fixture.wav_geometry(self.source)

        def fake_converter(command, **kwargs):
            self.assertIn("aresample=48000:resampler=swr:dither_method=none", command)
            self.assertNotIn("-ac", command)
            self.assertTrue(kwargs["check"])
            Path(command[-1]).write_bytes(bytes(480 * 6))

        with patch.object(fixture.subprocess, "run", side_effect=fake_converter):
            actual = fixture.derive(self.source, dest, "ffmpeg", 48000, geometry)
        self.assertEqual(actual["frames"], 480)
        self.assertEqual(fixture.wav_geometry(dest), actual)
        self.assertTrue(self.source.exists())

    def test_bad_output_does_not_publish_destination(self):
        geometry = fixture.wav_geometry(self.source)
        for size in (0, 7, 300 * 6):
            dest = self.root / "derived.wav"

            def fake_converter(command, **kwargs):
                Path(command[-1]).write_bytes(bytes(size))

            with patch.object(fixture.subprocess, "run", side_effect=fake_converter):
                with self.assertRaises(ValueError):
                    fixture.derive(self.source, dest, "ffmpeg", 48000, geometry)
            self.assertFalse(dest.exists())

    def test_no_overwrite_or_alias(self):
        geometry = fixture.wav_geometry(self.source)
        with self.assertRaises(ValueError):
            fixture.derive(self.source, self.source, "ffmpeg", 48000, geometry)

    def test_complete_pair_published_only_after_both_arms(self):
        reference = self.root / "reference.wav"
        write_wav(reference, frames=442)
        converter = self.root / "converter.exe"
        converter.write_bytes(b"fixture converter")
        pins = {"prepared": fixture.sha256_file(self.source),
                "reference": fixture.sha256_file(reference)}
        output = self.root / "output"

        def fake_converter(command, **kwargs):
            source = Path(command[command.index("-i") + 1])
            count = fixture.expected_frames(fixture.wav_geometry(source)["frames"], 44100, 48000)
            Path(command[-1]).write_bytes(bytes(count * 6))

        with patch.object(fixture, "EXPECTED", pins):
            with patch.object(fixture.subprocess, "run", side_effect=fake_converter):
                result = fixture.prepare(self.source, reference, output, 48000, converter)
        self.assertEqual(set(result["roles"]), {"prepared", "reference"})
        self.assertEqual(result["converter_sha256"], fixture.sha256_file(converter))
        for role in ("prepared", "reference"):
            self.assertEqual(result["roles"][role]["derived_sha256"],
                             fixture.sha256_file(output / (role + ".wav")))

    def test_second_arm_failure_rolls_back_first(self):
        reference = self.root / "reference.wav"
        write_wav(reference, frames=442)
        converter = self.root / "converter.exe"
        converter.write_bytes(b"fixture converter")
        pins = {"prepared": fixture.sha256_file(self.source),
                "reference": fixture.sha256_file(reference)}
        output = self.root / "output"

        def fake_converter(command, **kwargs):
            source = Path(command[command.index("-i") + 1])
            if source == reference:
                raise RuntimeError("converter failed")
            Path(command[-1]).write_bytes(bytes(480 * 6))

        with patch.object(fixture, "EXPECTED", pins):
            with patch.object(fixture.subprocess, "run", side_effect=fake_converter):
                with self.assertRaises(RuntimeError):
                    fixture.prepare(self.source, reference, output, 48000, converter)
        self.assertFalse(output.exists())
        self.assertEqual(fixture.sha256_file(self.source), pins["prepared"])
        self.assertEqual(fixture.sha256_file(reference), pins["reference"])

    def test_original_mutation_during_src_refuses_pair_publication(self):
        reference = self.root / "reference.wav"
        write_wav(reference, frames=442)
        converter = self.root / "converter.exe"
        converter.write_bytes(b"fixture converter")
        pins = {"prepared": fixture.sha256_file(self.source),
                "reference": fixture.sha256_file(reference)}
        output = self.root / "output"

        def fake_converter(command, **kwargs):
            source = Path(command[command.index("-i") + 1])
            count = fixture.expected_frames(fixture.wav_geometry(source)["frames"], 44100, 48000)
            Path(command[-1]).write_bytes(bytes(count * 6))
            if source == reference:
                converter.write_bytes(b"changed converter")

        with patch.object(fixture, "EXPECTED", pins):
            with patch.object(fixture.subprocess, "run", side_effect=fake_converter):
                with self.assertRaisesRegex(ValueError, "changed during"):
                    fixture.prepare(self.source, reference, output, 48000, converter)
        self.assertFalse(output.exists())

    def test_unknown_benchmark_rejected_before_output(self):
        reference = self.root / "reference.wav"
        write_wav(reference, frames=442)
        output = self.root / "output"
        with self.assertRaisesRegex(ValueError, "identity mismatch"):
            fixture.prepare(self.source, reference, output, 48000, "ffmpeg")
        self.assertFalse(output.exists())


if __name__ == "__main__":
    unittest.main()
