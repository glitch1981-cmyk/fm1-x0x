#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Structural and level check for the FM-1 Dub Techno 8-slice WAV."""
import math
import struct
import wave
from pathlib import Path

PATH = Path(__file__).resolve().parents[1] / "assets/dub_techno/DUBDMIN.wav"
RATE, FRAMES = 22050, 44100

with wave.open(str(PATH), "rb") as wf:
    assert wf.getnchannels() == 1, "must be mono"
    assert wf.getsampwidth() == 2, "must be PCM16"
    assert wf.getframerate() == RATE, "must be 22050 Hz"
    assert wf.getnframes() == FRAMES, "must be exactly 2 seconds"
    pcm = struct.unpack("<" + "h" * FRAMES, wf.readframes(FRAMES))

rms_values, peaks = [], []
for i in range(8):
    start, end = FRAMES * i // 8, FRAMES * (i + 1) // 8
    chunk = pcm[start:end]
    rms_values.append(math.sqrt(sum(v * v for v in chunk) / len(chunk)))
    peaks.append(max(abs(v) for v in chunk))

assert max(abs(v) for v in pcm) < 32767, "clipping detected"
spread_db = 20.0 * math.log10(max(rms_values) / min(rms_values))
assert spread_db < 0.5, f"slice RMS mismatch: {spread_db:.2f} dB"
print("PASS: mono PCM16, 22050 Hz, 2.000 s, 8 equal slices, no clipping")
print("slice RMS spread: %.3f dB" % spread_db)
print("slice peaks:", " ".join(str(v) for v in peaks))
