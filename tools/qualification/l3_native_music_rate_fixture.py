"""Derive isolated stereo PCM24 music fixtures at supported native rates.

The original private benchmark is hash-pinned. Derived fixtures are
qualification inputs, not replacements for the original musical baseline.
Never upload source or derived audio in diagnostic artifacts.
"""
import argparse
import json
import struct
import subprocess
import tempfile
import wave
from pathlib import Path

from l3_music_replay_provenance import EXPECTED, sha256_file

RATES = (44100, 48000, 88200, 96000, 176400, 192000)


def wav_geometry(path):
    """Read RIFF/WAVE PCM or IEEE float geometry without decoding audio."""
    path = Path(path)
    size = path.stat().st_size
    with path.open("rb") as stream:
        header = stream.read(12)
        if len(header) != 12 or header[:4] != b"RIFF" or header[8:] != b"WAVE":
            raise ValueError("not a supported RIFF WAVE")
        boundary = struct.unpack_from("<I", header, 4)[0] + 8
        if boundary != size:
            raise ValueError("RIFF size mismatch")
        fmt = data_size = None
        while stream.tell() < boundary:
            chunk = stream.read(8)
            if len(chunk) != 8:
                raise ValueError("truncated RIFF chunk")
            kind, length = struct.unpack("<4sI", chunk)
            start = stream.tell()
            next_chunk = start + length + (length & 1)
            if next_chunk > boundary:
                raise ValueError("chunk outside RIFF")
            if kind == b"fmt ":
                if fmt is not None or length < 16 or length > 65536:
                    raise ValueError("invalid format chunk")
                fmt = stream.read(length)
            elif kind == b"data":
                if data_size is not None:
                    raise ValueError("multiple data chunks")
                data_size = length
            stream.seek(next_chunk)
        if fmt is None or data_size is None:
            raise ValueError("missing fmt or data")
        tag, channels, rate, byte_rate, align, bits = struct.unpack_from("<HHIIHH", fmt)
        if tag == 0xFFFE:
            if len(fmt) < 40 or struct.unpack_from("<H", fmt, 16)[0] < 22:
                raise ValueError("truncated extensible WAV")
            valid_bits, channel_mask = struct.unpack_from("<HI", fmt, 18)
            guid = fmt[24:40]
            if (guid[4:] != bytes.fromhex("00001000800000aa00389b71")
                    or valid_bits <= 0 or valid_bits > bits
                    or channel_mask not in (0, 3)):
                raise ValueError("unsupported extensible subtype or stereo channel mask")
            tag = struct.unpack_from("<I", guid)[0]
            if tag == 3 and valid_bits != bits:
                raise ValueError("invalid floating-point valid bits")
        if (tag not in (1, 3) or channels != 2 or rate not in RATES
                or bits not in ((16, 24, 32) if tag == 1 else (32, 64))
                or align != channels * (bits // 8) or byte_rate != rate * align
                or data_size == 0 or data_size % align):
            raise ValueError("unsupported or inconsistent stereo geometry")
        return {"rate": rate, "channels": channels, "bits": bits,
                "format": "pcm" if tag == 1 else "float",
                "frames": data_size // align}


def expected_frames(frames, source_rate, target_rate):
    """Nearest integer duration; converter may round by one frame."""
    if frames <= 0 or source_rate not in RATES or target_rate not in RATES:
        raise ValueError("invalid duration or rate")
    return (frames * target_rate + source_rate // 2) // source_rate


def derive(source, destination, ffmpeg, rate, original_geometry):
    if rate not in RATES:
        raise ValueError("unsupported native rate")
    source, destination = Path(source), Path(destination)
    if destination.exists() or source.resolve() == destination.resolve():
        raise ValueError("refusing existing or aliased destination")
    with tempfile.TemporaryDirectory(dir=destination.parent) as temp:
        raw = Path(temp) / "stereo.s24le"
        # No gain normalization, channel mixing, trimming or dithering.
        command = [str(ffmpeg), "-hide_banner", "-loglevel", "error", "-nostdin",
                   "-i", str(source), "-map", "0:a:0", "-vn", "-sn", "-dn",
                   "-af", f"aresample={rate}:resampler=swr:dither_method=none",
                   "-c:a", "pcm_s24le", "-f", "s24le", str(raw)]
        subprocess.run(command, check=True, capture_output=True)
        length = raw.stat().st_size
        frames = length // 6
        expected = expected_frames(original_geometry["frames"], original_geometry["rate"], rate)
        if length == 0 or length % 6 or abs(frames - expected) > 1:
            raise ValueError("derived PCM duration or alignment mismatch")
        staged = Path(temp) / "derived.wav"
        with wave.open(str(staged), "wb") as out, raw.open("rb") as inp:
            out.setnchannels(2)
            out.setsampwidth(3)
            out.setframerate(rate)
            for block in iter(lambda: inp.read(6 * 65536), b""):
                out.writeframesraw(block)
        geometry = wav_geometry(staged)
        if geometry != {"rate": rate, "channels": 2, "bits": 24,
                        "format": "pcm", "frames": frames}:
            raise ValueError("derived WAV geometry mismatch")
        staged.rename(destination)
    return geometry


def prepare(prepared, reference, output, rate, ffmpeg):
    if rate not in RATES:
        raise ValueError("unsupported native rate")
    originals = {"prepared": Path(prepared), "reference": Path(reference)}
    if originals["prepared"].resolve() == originals["reference"].resolve():
        raise ValueError("aliased original inputs")
    identities = {role: sha256_file(path) for role, path in originals.items()}
    if identities != EXPECTED:
        raise ValueError("original benchmark identity mismatch")
    geometry = {role: wav_geometry(path) for role, path in originals.items()}
    output = Path(output)
    if output.exists() or any(output.resolve() in path.resolve().parents for path in originals.values()):
        raise ValueError("output must be new and must not contain original audio")
    output.parent.mkdir(parents=True, exist_ok=True)
    converter_hash = sha256_file(ffmpeg)
    result = {"schema": "rgsml.native-music-rate-fixture/1", "target_rate": rate,
              "converter_sha256": converter_hash, "roles": {}}
    # Publish both files as one directory transaction. A failed second arm
    # cannot leave the first arm looking like a valid complete fixture.
    with tempfile.TemporaryDirectory(dir=output.parent) as temp:
        stage = Path(temp) / "pair"
        stage.mkdir()
        for role, source in originals.items():
            dest = stage / (role + ".wav")
            actual = derive(source, dest, ffmpeg, rate, geometry[role])
            result["roles"][role] = {"original_sha256": identities[role],
                                     "original_geometry": geometry[role],
                                     "derived_sha256": sha256_file(dest),
                                     "derived_geometry": actual}
        if result["roles"]["prepared"]["derived_sha256"] == result["roles"]["reference"]["derived_sha256"]:
            raise ValueError("derived Prepared and Reference are identical")
        if ({role: sha256_file(path) for role, path in originals.items()} != identities
                or sha256_file(ffmpeg) != converter_hash):
            raise ValueError("original input or converter changed during fixture generation")
        stage.rename(output)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("prepared", "reference", "output-dir", "manifest", "ffmpeg"):
        parser.add_argument("--" + key, required=True)
    parser.add_argument("--rate", type=int, choices=RATES, required=True)
    args = parser.parse_args()
    manifest = Path(args.manifest)
    audio_root = Path(args.output_dir).resolve()
    if (manifest.exists() or manifest.resolve() in (Path(args.prepared).resolve(), Path(args.reference).resolve(), audio_root)
            or audio_root in manifest.resolve().parents):
        raise ValueError("manifest must be new and outside audio fixture directory")
    data = prepare(args.prepared, args.reference, args.output_dir, args.rate, args.ffmpeg)
    manifest.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
