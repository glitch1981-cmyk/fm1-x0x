# Dub Techno 8-slice Break loop

This folder contains one original, dry, one-bar loop for the FM-1's stock Break player.

- `DUBDMIN.wav`: mono PCM16, 22050 Hz, exactly 2 seconds at 120 BPM
- Eight equal 1/8-note slices; the stock Break player performs the slicing
- Eight distinct roles: deep Dm7 stab, low D/A resonance, metallic chord, FM-like bell,
  airy noise texture, resonant pluck, open Dm9 voicing and dark closing accent
- Tonal palette: D natural minor (with E as the ninth colour); all pitched material stays
  within the same harmonic family
- Slice levels are matched by static gain only; no compressor, limiter, delay or reverb
- The original Break engine, slice selection, sequencer, controls and Pitch path are unchanged
- 808 and both 303B instruments are untouched

Regenerate and check the loop:

```
python3 tools/gen_dub_techno_8slice.py
python3 tools/check_dub_techno_8slice.py
```

This is a sample-bank change only. A real playback check still needs the FM-1 hardware.
