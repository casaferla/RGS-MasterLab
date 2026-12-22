"""Exercise the actual pinned converter on short, distinct stereo channels."""
import argparse
import math
import struct
import tempfile
import wave
from pathlib import Path

from l3_native_music_rate_fixture import RATES, derive, wav_geometry


def write_probe(path):
    rate = 44100
    payload = bytearray()
    for i in range(rate):
        left = round(10000 * math.sin(2 * math.pi * 997 * i / rate))
        right = round(7000 * math.sin(2 * math.pi * 1723 * i / rate))
        payload.extend(struct.pack("<hh", left, right))
    with wave.open(str(path), "wb") as stream:
        stream.setnchannels(2)
        stream.setsampwidth(2)
        stream.setframerate(rate)
        stream.writeframes(payload)


def measure_channels(path, rate):
    with wave.open(str(path), "rb") as stream:
        # Use the central 500 ms, clear of the converter's edge transients.
        stream.setpos(rate // 4)
        payload = stream.readframes(rate // 2)
    if len(payload) != (rate // 2) * 6:
        raise ValueError("short probe read")
    sums = [[[0.0, 0.0] for _ in range(2)] for _ in range(2)]
    frequencies = (997, 1723)
    for i in range(rate // 2):
        t = i / rate
        for channel in range(2):
            start = i * 6 + channel * 3
            value = int.from_bytes(payload[start:start + 3], "little", signed=True) / 8388608.0
            for tone, frequency in enumerate(frequencies):
                angle = 2 * math.pi * frequency * t
                sums[channel][tone][0] += value * math.sin(angle)
                sums[channel][tone][1] += value * math.cos(angle)
    return [[math.hypot(*value) * 4 / rate for value in row] for row in sums]


def run(ffmpeg):
    with tempfile.TemporaryDirectory() as temp:
        root = Path(temp)
        source = root / "probe.wav"
        write_probe(source)
        geometry = wav_geometry(source)
        for rate in RATES:
            dest = root / f"probe-{rate}.wav"
            actual = derive(source, dest, ffmpeg, rate, geometry)
            if actual["frames"] != rate or actual["channels"] != 2:
                raise ValueError(f"probe duration/channel mismatch at {rate}")
            values = measure_channels(dest, rate)
            # Quadrature projection is phase-independent; other-channel leakage stays low.
            if not (0.28 < values[0][0] < 0.33 and 0.19 < values[1][1] < 0.24
                    and values[0][1] < 0.003 and values[1][0] < 0.003):
                raise ValueError(f"probe channel/tone identity mismatch at {rate}: {values}")
            print(f"NATIVE_SRC_PROBE_PASS Fs={rate} channels=2 frames={rate}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--ffmpeg", required=True)
    run(parser.parse_args().ffmpeg)
