# Built-in Dub Techno Break bank

This folder is passed directly to `gen_break_bank.py` by setting `X0X_BREAK_BANK`.

It contains one built-in loop, `DUBDMIN`, with a musical length of one bar at 120 BPM. The source is the original two-second mono 22050 Hz WAV in `../DUBDMIN.wav`; the firmware build converts it to the same IMA ADPCM format used by the Break player.

Build from the repository root:

```sh
X0X_BREAK_BANK=assets/dub_techno/builtin_bank ./build.sh
```

This replaces the default generated 909 Break loops with this single built-in Dub Techno loop. It does not change the Break DSP, controls, sequencer, 808, or either 303. The eight slices remain the Break player's normal equal divisions of the loop.

The WAV is intentionally kept dry; no playback effects are added by this bank.
