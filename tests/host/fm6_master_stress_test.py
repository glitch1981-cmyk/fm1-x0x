#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Exercise the real X0X app render path: FM6 chord + 303 + 909 through FX and master."""
import math
import pathlib
import struct
import subprocess
import sys
import tempfile
import wave

if len(sys.argv) != 2:
    raise SystemExit("usage: fm6_master_stress_test.py HOST_EXECUTABLE")
host = pathlib.Path(sys.argv[1]).resolve()
scenario = pathlib.Path("tests/scenarios/fm6_master_stress.x0x").resolve()

with tempfile.TemporaryDirectory(prefix="x0x-fm6-master-") as td:
    outdir = pathlib.Path(td)
    run = subprocess.run([str(host), str(scenario), str(outdir)], text=True,
                         stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    print(run.stdout)
    if run.returncode:
        raise SystemExit(f"host scenario failed: {run.returncode}")
    wav_path = outdir / "fm6_master_stress.wav"
    if not wav_path.is_file():
        raise SystemExit("host did not produce the stress WAV")
    with wave.open(str(wav_path), "rb") as stream:
        channels = stream.getnchannels()
        rate = stream.getframerate()
        width = stream.getsampwidth()
        frames = stream.getnframes()
        raw = stream.readframes(frames)
    if (channels, rate, width) != (2, 44100, 2):
        raise SystemExit(f"unexpected WAV format: {channels}ch {rate}Hz {width}bytes")
    samples = struct.unpack("<" + "h" * (len(raw) // 2), raw)
    if not samples:
        raise SystemExit("empty stress render")
    peak = max(abs(x) for x in samples)
    clipped = sum(abs(x) >= 32767 for x in samples)
    rms = math.sqrt(sum(float(x) * x for x in samples) / len(samples))
    # Last 500 ms: the FX tail should still be present after the chord and drums stop.
    tail_start = max(0, frames - 22050)
    tail = samples[tail_start * 2:]
    tail_rms = math.sqrt(sum(float(x) * x for x in tail) / max(1, len(tail)))
    peak_dbfs = 20.0 * math.log10(max(peak / 32768.0, 1e-12))
    print(f"FM6 integrated stereo render: frames={frames} peak={peak} ({peak_dbfs:.2f} dBFS) "
          f"rms={rms:.1f} tail_rms={tail_rms:.2f} clipped_samples={clipped}")
    if frames < 44100 * 3:
        raise SystemExit("stress render shorter than 3 seconds")
    if peak < 1000 or rms < 20:
        raise SystemExit("stress render unexpectedly quiet: instrument routing may be broken")
    if clipped:
        raise SystemExit("unexpected full-scale PCM clipping in integrated render")
    if tail_rms < 0.5:
        raise SystemExit("FX tail is absent or unexpectedly short")
print("fm6 integrated master stress: PASS")
