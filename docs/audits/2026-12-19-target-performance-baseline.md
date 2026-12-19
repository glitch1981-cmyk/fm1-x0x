# FM-1 target performance and memory checkpoint — 2026-12-19

## Repository state

- Repository: `glitch1981-cmyk/fm1-x0x`
- Branch: `work`
- HEAD at checkpoint: `7c04a3ee9745dceb10ec58170f7aad0f8ef3d529`
- The latest verified target firmware build is source commit `fd01d2e67826da5641df0d0163bbcde7c6b77d0c`, workflow run `50464343272`.
- Comparing that build commit with current HEAD shows three later commits and only documentation / build-report tooling changes. No firmware source file changed after the verified build.
- Instrument set remains FM6 + TR-909 + one 303. 808, Break and the second 303 remain excluded.

## Latest verified target build

- Target: `FM-1_900`
- Application image: 372,296 bytes
- Package: 609,682 bytes
- Static RAM (.data + .bss): 97,816 / 98,304 bytes; 488 bytes free.
- DSP POOL: 335,700 / 344,064 bytes; 8,364 bytes free.
- Configured minimum DSP POOL headroom: 8,192 bytes; measured margin above that minimum: 172 bytes.
- App SHA-256: `0d474ea407e445ea95923a0995dca34243bce9fc480f112544fed894446adac7`
- Package SHA-256: `55b27d3132e90b8e63d8562d73c4a04d074a3b940c874738bc585d252ef6aed0`
- Build, repository tests, package checksums and provenance verification passed.
- No target CPU-cycle worst-case measurement or physical FM-1 test was included.

## Existing on-device performance instrumentation

The firmware already has a real-device performance screen and deterministic test; no new diagnostic buffer is needed.

- Audio DMA renders 512 stereo frames per half-buffer at 44.1 kHz. The deadline is approximately 11.61 ms per half.
- `main_fm1.c::render_block()` measures actual render wall time with TIMER4 (24 MHz), computes average and peak audio load, counts DMA deadline misses, and feeds the overload guard.
- `engine.c` records stage timings for 909, 303, FX, MASTER, sequencer and FM6.
- The PERF screen reports CPU clock when the core cycle counter is running, load, peak, dropouts, stage shares, and optional fetch/read/write stalls.
- The cycle counter is explicitly marked unverified in `firmware/hal/fm1_perf.h`; the audio load percentage still uses TIMER4 elapsed time. If the screen says NO CYCLE COUNTER, clock/cycles-per-sample are unavailable, but load/peak/dropout timing remains available.
- Leave STALLS off for the first pass. Enabling the experimental stall counters is not required for the primary load measurement.

## Built-in PERF TEST coverage

`GLO > PERFORMANCE > RUN PERF TEST` runs three factory-sound scenarios:

1. FACTORY LOOP — 909 + 303.
2. ALL THREE — 909 + 303 + sparse FM6 notes.
3. WORST CASE — dense 909 pattern plus 64-step FM6 chord notes, with the 303 active.

Each scenario gets 1 second to settle and 3 seconds of measurement. The test disables motion and the overload guard so it measures full-quality engine cost. It restores the user's patterns, sound, tempo, mutes, chain and song mode afterward; it does not write the project.

## Next verification

1. Run the target build on this HEAD so the corrected RAM-map report parser is exercised and the largest .data/.bss/.pool sections and owning symbols are printed.
2. Confirm full host regression and firmware packaging/provenance on the same HEAD.
3. On a physical FM-1, open GLO > PERFORMANCE, run RUN PERF TEST, and record the three rows: stage-share total, peak load and cycles/sample where available.
4. After the benchmark, play the user's normal dense pattern for several minutes and record LOAD, PEAK and DROPOUTS. Do not infer hardware stability from the host simulator.
5. Only after the measurements identify the bottleneck, consider a memory or DSP optimization. Preserve sound and compare against the existing reference/golden tests; do not reduce quality or change 303/909/FM6 algorithms by guesswork.

## Acceptance limits

- No firmware candidate is declared hardware-accepted until the physical FM-1 is tested.
- Do not consume the remaining 488 bytes of static RAM or reduce POOL below the configured 8,192-byte minimum reserve.
- Do not claim target CPU load from host render timing.
