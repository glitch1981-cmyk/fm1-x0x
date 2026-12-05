# Dub Techno 8-slice prototype

- **File:** `dub_techno_Dm_120bpm_8slice.wav`
- **Format:** mono PCM16, 22,050 Hz
- **Length:** one 4/4 bar at 120 BPM (2.000 s)
- **Slices:** 8 equal eighth-note slices (0.250 s each)
- **Harmony:** D-minor family progression: Dm9, Bbmaj9, Fmaj9, Cadd9, each with a second voicing
- **Leveling:** each slice is RMS-normalized to a common target, with peak headroom and a short end fade
- **Sound design:** original synthesized warm saw/triangle chord stabs, subtle filtered noise transient and a restrained short echo; no commercial samples used

This is a listening prototype only. It is **not yet wired into the firmware**. The existing Break slicer divides the selected loop into eight equal slices, so this single-bar WAV is the correct shape for that path.

Pitch control can transpose the entire loop using the existing playback-rate control. That also changes playback duration/tempo; it is not independent pitch shifting.
Regenerate with `python3 tools/gen_dub_techno_8slice.py`.
