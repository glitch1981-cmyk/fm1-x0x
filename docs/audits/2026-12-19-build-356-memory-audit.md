# FM-1 performance audit — build 356 — 2026-12-19

## Build result

- Branch: `work`
- Source: `e3c58548d3a078e74944f7805bd0df332a7e4527`
- GitHub Actions run: `50495793531`
- Result: build PASS, tests PASS, checksums PASS, provenance verification PASS.
- Target package: `FM-1_900`, `x0x.fwsc`, 609,682 bytes.
- Application image: `x0x-app.bin`, 372,296 bytes.
- Package SHA-256: `55b27d3132e90b8e63d8562d73c4a04d074a3b940c874738bc585d252ef6aed0`.
- Application SHA-256: `0d474ea407e445ea95923a0995dca34243bce9fc480f112544fed894446adac7`.
- Downloaded the Actions artifact and independently checked both package hashes against `SHA256SUMS`: PASS.

## Regression

- The workflow completed every build, test, checksum, attestation and upload step successfully.
- The test log ends with `all tests passed`.
- FM6 test `fm6-voice-frame`: PASS.
- No physical FM-1 performance result is available yet.

## Memory map findings

Target memory report:

- Static RAM (.data + .bss): 97,816 / 98,304 bytes; 488 bytes free.
- DSP POOL: 335,700 / 344,064 bytes; 8,364 bytes free.
- POOL minimum reserve: 8,192 bytes; only 172 bytes above that configured reserve.

Largest POOL contributions reported by the linker:

| Object / symbol | Size | Meaning |
| --- | ---: | --- |
| `dly_buf` | 176,400 B | 88,200-sample int16 delay line (about 2 seconds at 44.1 kHz) |
| `fx` | 17,956 B | Shared FX state, including ROOM reverb state |
| `d909` | 7,552 B | TR-909 DSP state |
| `fm6` | 3,104 B | FM6 DSP state |
| `cv_px` | 69,120 B | UI canvas/pixel buffer |
| `undo_shadow` | 38,224 B | Undo shadow copy of project state |
| `undo` | 20,636 B | Undo history pool and bookkeeping |

The delay line is the largest single allocation. The UI canvas and undo state are also substantial, but each supports a visible product feature. No allocation should be reduced without measuring the actual feature trade-off and re-running audio/reference tests. Do not remove or reduce the delay, ROOM, FM6, sequencer, undo, or UI functionality by assumption.

## Immediate next action: hardware benchmark

Install this verified `x0x.fwsc` package on the physical FM-1 and run:

1. `GLO > PERFORMANCE`.
2. Leave STALLS OFF for the first measurement.
3. Select `RUN PERF TEST` and let all three scenarios finish.
4. Record the three rows: FACTORY LOOP, ALL THREE, WORST CASE. Capture load average, peak, and cycles/sample if the counter is available.
5. On the same firmware, run the user's normal dense pattern for several minutes and record LOAD, PEAK and DROPOUTS.

The test is designed to restore the user's project/pattern state and not save over it. Do not treat the host/CI build as a substitute for this device measurement.

## Decision gate

Only use measurements to select the next optimization. Current memory margins are too small for speculative feature additions. Preserve sound and compare any DSP change against the original reference/golden tests. No DSP algorithm or sound behavior was changed in this audit.
