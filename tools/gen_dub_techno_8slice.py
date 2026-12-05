#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Generate a dry, original Dub Techno loop for the FM-1's stock 8-slice Break player.

Output: assets/dub_techno/DUBDMIN.wav and
        assets/dub_techno/dub_techno_Dm_120bpm_8slice.wav
Mono PCM16, 22050 Hz, exactly one 4/4 bar at 120 BPM.
Eight deliberately different textures in a shared D-natural-minor palette.
No third-party samples, delay, reverb, compression or limiter.
"""
import math
import struct
import wave
from pathlib import Path

SR = 22050
TOTAL = 44100
ROOT = Path(__file__).resolve().parents[1] / "assets" / "dub_techno"


def hz(note):
    return 440.0 * (2.0 ** ((note - 69) / 12.0))


def sine(freq, t, phase=0.0):
    return math.sin(2.0 * math.pi * freq * t + phase)


def saw(freq, t):
    return 2.0 * ((freq * t) % 1.0) - 1.0


def tri(freq, t):
    return 2.0 / math.pi * math.asin(math.sin(2.0 * math.pi * freq * t))


def make_slices():
    state = 0x0D0B2026
    noise_lp = 0.0
    slices = []
    lengths = [((TOTAL * (i + 1)) // 8) - ((TOTAL * i) // 8) for i in range(8)]

    def noise():
        nonlocal state
        state ^= (state << 13) & 0xFFFFFFFF
        state ^= state >> 17
        state ^= (state << 5) & 0xFFFFFFFF
        state &= 0xFFFFFFFF
        return state / 2147483648.0 - 1.0

    for part, count in enumerate(lengths):
        samples = []
        for i in range(count):
            t = i / SR
            y, env = 0.0, 1.0

            if part == 0:  # Deep Dm7 chord stab
                freqs = [hz(n) for n in (50, 53, 57, 60)]
                for j, f in enumerate(freqs):
                    y += 0.19 * (0.72 * saw(f * (1.0 + (j - 1.5) * 0.0005), t)
                                 + 0.28 * tri(f, t))
                env = min(1.0, t / 0.009) * math.exp(-t / 0.16)

            elif part == 1:  # Low D/A resonant body
                d, a = hz(38), hz(45)
                y = 0.62 * sine(d, t) + 0.25 * sine(2.0 * d * 1.003, t) + 0.30 * sine(a, t)
                env = min(1.0, t / 0.018) * math.exp(-t / 0.205)

            elif part == 2:  # Inharmonic metallic chord
                for j, f in enumerate(hz(n) for n in (62, 65, 69)):
                    y += 0.17 * sine(f, t) * math.exp(-t / 0.10)
                    y += 0.105 * sine(f * 2.71, t, j * 0.61) * math.exp(-t / 0.058)
                    y += 0.045 * sine(f * 4.13, t, j * 0.33) * math.exp(-t / 0.034)

            elif part == 3:  # FM-like A bell with D tonal anchor
                carrier, mod = hz(69), hz(50)
                index = 2.15 * math.exp(-t / 0.085)
                y = 0.48 * sine(carrier, t, index * sine(mod, t))
                y += 0.17 * sine(hz(62), t) * math.exp(-t / 0.14)
                env = min(1.0, t / 0.002) * math.exp(-t / 0.17)

            elif part == 4:  # Air/noise texture over D-A-C bed
                noise_lp += 0.095 * (noise() - noise_lp)
                y = 0.19 * (sine(hz(50), t) + 0.72 * sine(hz(57), t)
                            + 0.55 * sine(hz(60), t)) + 0.28 * noise_lp
                env = min(1.0, t / 0.028) * math.exp(-t / 0.24)

            elif part == 5:  # Short resonant F-A-D pluck
                for f in (hz(53), hz(57), hz(62)):
                    y += 0.25 * (sine(f, t) + 0.26 * sine(f * 2.02, t))
                env = min(1.0, t / 0.0018) * math.exp(-t / 0.061)

            elif part == 6:  # Open Dm9 voicing
                freqs = [hz(n) for n in (50, 53, 57, 60, 64)]
                for j, f in enumerate(freqs):
                    y += 0.15 * (0.62 * tri(f * (1.0 + (j - 2) * 0.00035), t)
                                 + 0.38 * sine(f, t))
                env = min(1.0, t / 0.014) * math.exp(-t / 0.19)

            else:  # Dark low Dm7 closing accent
                for f in (hz(38), hz(45), hz(50), hz(53), hz(60)):
                    y += 0.13 * (0.55 * tri(f, t) + 0.45 * sine(f, t))
                env = min(1.0, t / 0.012) * math.exp(-t / 0.22)

            fade_n = round(SR * 0.006)
            fade = (count - 1 - i) / fade_n if i >= count - fade_n else 1.0
            samples.append(y * env * max(0.0, fade))

        rms = math.sqrt(sum(v * v for v in samples) / count)
        peak = max(abs(v) for v in samples)
        slices.append((samples, rms, peak))

        if part == 4:
            noise_lp = 0.0

    return slices, lengths


def render():
    slices, lengths = make_slices()
    levels = sorted(row[1] for row in slices)
    target_rms = (levels[3] + levels[4]) / 2.0
    pcm = []
    reports = []

    for samples, rms, peak in slices:
        gain = min(target_rms / max(rms, 1e-12), 0.82 / max(peak, 1e-12))
        matched = [v * gain for v in samples]
        reports.append(math.sqrt(sum(v * v for v in matched) / len(matched)))
        pcm.extend(max(-32768, min(32767, int(v * 32767.0 + (0.5 if v >= 0 else -0.5))))
                   for v in matched)

    if max(abs(v) for v in pcm) >= 32767:
        raise SystemExit("generated audio unexpectedly clipped")

    ROOT.mkdir(parents=True, exist_ok=True)
    for name in ("DUBDMIN.wav", "dub_techno_Dm_120bpm_8slice.wav"):
        path = ROOT / name
        with wave.open(str(path), "wb") as wf:
            wf.setnchannels(1)
            wf.setsampwidth(2)
            wf.setframerate(SR)
            wf.writeframes(struct.pack("<" + "h" * len(pcm), *pcm))

    print("Generated dry Dub Techno loop:")
    print("mono PCM16 / 22050 Hz / 2.000 s / 8 equal slices / D natural minor")
    print("slice lengths:", lengths)
    print("matched slice RMS:", " ".join(f"{v:.4f}" for v in reports))
    print("peak:", max(abs(v) for v in pcm) / 32768.0)


if __name__ == "__main__":
    render()
