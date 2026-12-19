# FM6 integrated mixer, FX and master stress test

Date: 2026-12-19
Branch: `work`
Test workflow: [FM6 DSP host tests, run 50461575809](https://github.com/glitch1981-cmyk/fm1-x0x/actions/runs/50461575809)
Audio artifact: `fm6-integrated-master-stress` (limited and limiter-bypassed WAVs)

## What the test runs

This test uses the actual X0X application host simulator and the full `engine_render()` path, not an isolated FM6 DSP function.

One timeline contains:
- a six-note FM6 chord on the default FM6 MIDI channel;
- simultaneous 303 bass notes and 909 kick/snare hits on their default channels;
- FM6 part level and both reverb/delay sends at maximum, with stereo pan centred;
- ROOM reverb and tempo-synchronised delay enabled with high send levels and feedback;
- the global master compressor configured at a high ratio and +24 dB makeup;
- the final master limiter enabled for the primary render.

The exact same MIDI and FX timeline is rendered a second time with only the master limiter disabled. Both runs are 44.1 kHz stereo PCM and use the same host-simulated FM-1 application code.

## Results

| Measurement | Limiter ON | Limiter OFF |
|---|---:|---:|
| Render length | 147,456 frames | 147,456 frames |
| Peak | 13,138 / 32,768 | 16,383 / 32,768 |
| Peak level | -7.94 dBFS | -6.02 dBFS |
| RMS | 5,112.9 | 5,349.2 |
| Last 500 ms RMS | 6,397.40 | 6,563.52 |
| Full-scale PCM samples | 0 | 0 |

The enabled limiter lowers the integrated peak by **1.92 dB** compared with the bypassed render. The stress render remains active through the final tail window; neither output contains full-scale PCM clipping.

The host regression reports `fm6 integrated master stress: PASS`.

## What this establishes

- FM6 reaches the real application mixer rather than being tested only as a standalone voice engine.
- Six FM6 voices can render in the same timeline as the 303 and 909.
- FM6 dry signal and its reverb/delay sends pass through the shared FX bus.
- The global master compressor and limiter process the integrated stereo output.
- The limiter has a measurable effect under this deliberately hot input condition, without full-scale PCM clipping.

## Limits and next checks

- This is a deterministic host-simulator test, not a physical FM-1 audio measurement or listening test.
- The integrated scenario currently uses the project's default FM6 factory patch; the earlier paired source tests cover all eight factory patches before the mixer/master chain.
- The limiter-bypassed path still has the engine's final output clamp and codec scaling. The comparison isolates the limiter's contribution, not an unclamped floating-point master output.
- This does not yet establish target-chip worst-case DSP load, codec behaviour, or thermal/real-time stability on the FM-1.

No FM6, mixer, FX or master DSP source algorithm was changed for this test. The new test and scenario are in `tests/host/fm6_master_stress_test.py` and `tests/scenarios/fm6_master_stress.x0x`.


## Target firmware build verification

A separate target firmware build and provenance verification completed successfully on 2026-12-19:

- Workflow: [Build and attest firmware, run 50464343272](https://github.com/glitch1981-cmyk/fm1-x0x/actions/runs/50464343272)
- Source commit: `fd01d2e67826da5641df0d0163bbcde7c6b77d0c`
- Target identity: `FM-1_900`
- Application image: 372,296 bytes
- Static RAM (.data + .bss): 97,816 / 98,304 bytes; 488 bytes free
- DSP POOL: 335,700 / 344,064 bytes; 8,364 bytes free
- Firmware package: 609,682 bytes
- Application SHA-256: `0d474ea407e445ea95923a0995dca34243bce9fc480f112544fed894446adac7`
- Firmware package SHA-256: `55b27d3132e90b8e63d8562d73c4a04d074a3b940c874738bc585d252ef6aed0`
- Build, repository tests, package checksum generation, provenance attestation and verification all passed.

The sizes and hashes match the previous successful target build exactly. The audit-only workflow trigger change did not change the firmware payload. RAM headroom remains critically low at 488 bytes; DSP POOL headroom is 8,364 bytes, only 172 bytes above the configured 8,192-byte minimum margin. No target CPU-cycle measurement was produced by this CI run, and no physical FM-1 device test was performed. Host-simulator timing must not be interpreted as target DSP load.
