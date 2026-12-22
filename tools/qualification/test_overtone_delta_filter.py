"""Synthetic offline numerical regression for the packaged Overtone delta filter.
Run with Python and FFmpeg on PATH. No worker, user audio or playback needed.
"""
import pathlib
import re
import struct
import subprocess
import tempfile

SCRIPT = pathlib.Path(__file__).with_name('Run-Overtone-15F-Diagnostic.ps1')
source = SCRIPT.read_text(encoding='utf-8')
# Exercise the exact PowerShell filter literal rather than a duplicate recipe.
delta = re.search(r"\$deltaFilter='([^']+)'\+\$filter\+'\[delta\]'", source).group(1)
resample = re.search(r'\$filter="([^\"]+)"', source).group(1)


def ff(*args):
    return subprocess.check_output(['ffmpeg', '-hide_banner', '-loglevel', 'error', *map(str, args)])


with tempfile.TemporaryDirectory() as directory:
    path = pathlib.Path(directory)
    x, f, output = (path / n for n in ('x.wav', 'f.wav', 'delta.wav'))
    ff('-f', 'lavfi', '-i', 'aevalsrc=0.25|0.125:s=48000:d=0.2', '-c:a', 'pcm_f32le', x)
    ff('-f', 'lavfi', '-i', 'aevalsrc=0.375|0.0625:s=48000:d=0.2', '-c:a', 'pcm_f32le', f)
    original_x = x.read_bytes()
    original_f = f.read_bytes()
    for rate in (44100, 48000, 88200, 96000, 176400, 192000):
        n = rate // 5
        filter_graph = delta + resample.replace('${rate}', str(rate)).replace('$n', str(n)) + '[delta]'
        ff('-y', '-i', f, '-i', x, '-filter_complex', filter_graph, '-map', '[delta]', '-c:a', 'pcm_f64le', output)
        raw = ff('-i', output, '-f', 'f64le', '-')
        assert len(raw) == n * 2 * 8, rate
        left, right = struct.unpack_from('<dd', raw, (n // 2) * 16)
        assert abs(left - 0.125) < 1e-6 and abs(right + 0.0625) < 1e-6, (rate, left, right)
        print(f'{rate}: exact frame count {n}, signed delta {left:.9f}/{right:.9f} PASS')
    assert x.read_bytes() == original_x and f.read_bytes() == original_f
