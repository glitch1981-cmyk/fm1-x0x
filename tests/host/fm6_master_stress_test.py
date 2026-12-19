#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Exercise the real X0X app render path: FM6 chord + 303 + 909 through FX and master."""
import math
import pathlib
import struct
import subprocess
import sys
import wave

if len(sys.argv) not in (2, 3):
    raise SystemExit("usage: fm6_master_stress_test.py HOST_EXECUTABLE [OUTPUT_DIR]")
host = pathlib.Path(sys.argv[1]).resolve()
scenario = pathlib.Path("tests/scenarios/fm6_master_stress.x0x").resolve()
outdir = pathlib.Path(sys.argv[2] if len(sys.argv) == 3 else "build/host/fm6_master_stress").resolve()
outdir.mkdir(parents=True, exist_ok=True)

def render(script, target):
    target.mkdir(parents=True, exist_ok=True)
    run = subprocess.run([str(host), str(script), str(target)], text=True,
                         stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    print(run.stdout)
    if run.returncode:
        raise SystemExit(f"host scenario failed: {run.returncode}")
    wav_path = target / "fm6_master_stress.wav"
    if not wav_path.is_file():
        raise SystemExit(f"host did not produce {wav_path}")
    with wave.open(str(wav_path), "rb") as stream:
        channels, rate, width = stream.getnchannels(), stream.getframerate(), stream.getsampwidth()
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
    tail = samples[max(0, frames - 22050) * 2:]
    tail_rms = math.sqrt(sum(float(x) * x for x in tail) / max(1, len(tail)))
    peak_dbfs = 20.0 * math.log10(max(peak / 32768.0, 1e-12))
    print(f"{target.name}: frames={frames} peak={peak} ({peak_dbfs:.2f} dBFS) "
          f"rms={rms:.1f} tail_rms={tail_rms:.2f} clipped_samples={clipped}")
    if frames < 44100 * 3 or peak < 1000 or rms < 20:
        raise SystemExit("stress render unexpectedly short or quiet")
    if tail_rms < 0.5:
        raise SystemExit("FX tail is absent or unexpectedly short")
    return peak, peak_dbfs, clipped

limited = render(scenario, outdir / "limited")
# Identical notes, mixer and effects; only the final master limiter is disabled.
unlimited_script = outdir / "fm6_master_stress_unlimited.x0x"
source = scenario.read_text()
if "param 4 0 11 1" not in source:
    raise SystemExit("scenario does not explicitly enable the master limiter")
unlimited_script.write_text(source.replace("param 4 0 11 1", "param 4 0 11 0", 1))
unlimited = render(unlimited_script, outdir / "unlimited")
if limited[2]:
    raise SystemExit("unexpected full-scale PCM clipping with master limiter enabled")
if limited[0] >= unlimited[0]:
    raise SystemExit("master limiter did not reduce the integrated output peak")
if 20.0 * math.log10(limited[0] / unlimited[0]) > -1.0:
    raise SystemExit("master limiter reduced peak by less than 1 dB under stress")
print(f"master limiter reduction: {20.0 * math.log10(limited[0] / unlimited[0]):.2f} dB")
print("fm6 integrated master stress: PASS")
