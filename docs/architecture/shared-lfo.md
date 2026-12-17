# Shared LFO architecture decision

Date: 2026-12-17
Repository: `glitch1981-cmyk/fm1-x0x`
Branch: `work`

## User decision

Use one reusable LFO implementation across the instrument architecture, with **independent per-instrument state and settings**. This is analogous to shared effects code, not a single modulation signal broadcast to every instrument.

## Common control contract

The initial LFO feature set is deliberately small:

- Rate
- Depth
- Waveform: Sine, Triangle, Square
- Destination: Pitch or Timbre

Each instrument that adopts the module owns its own LFO configuration, phase/state, enable state, and destination. Editing one instrument must never alter another instrument's LFO state.

## Integration boundary

1. Implement the reusable LFO as an isolated DSP utility with no dependency on FM6, 303, 909, UI, or project storage.
2. First consumer is FM6 only. Keep the module API generic, but do not connect or alter the 303 or TR-909 paths in this phase.
3. Keep the LFO disabled by default and make Depth=0 a strict no-op: rendered output must match the same patch with LFO absent.
4. FM6 destination adapters translate the generic bipolar modulation value into FM6 Pitch or Timbre modulation. Do not add a full modulation matrix.
5. Keep per-instrument settings/state ownership separate from the shared module implementation. A future instrument integration must be explicit and independently regression-tested.
6. Do not couple the LFO implementation to the FX bus. Effects and modulation are different signal-processing responsibilities; they may share architectural patterns, not runtime state or audio routing.
7. Preserve the existing 303/TR-909 DSP and UI behavior bit-for-bit where current regression coverage applies.

## Required tests before further integration

- Deterministic phase progression and rate bounds.
- Correct Sine, Triangle, and Square output ranges and periodicity.
- Independent state: advancing or changing one instance does not affect another.
- Disabled and Depth=0 produce an exact zero modulation signal.
- FM6 Pitch and Timbre destinations are bounded and do not mutate the stored source patch.
- FM6 audio comparison with LFO disabled/Depth=0 is sample-identical to the no-modulation baseline.
- Existing 303/TR-909 golden-render and reference suites remain green.
- Target RAM, DSP-pool, and CPU measurements include FM6 with the shared module active.

## Explicit non-goals

No shared/global LFO signal, no automatic connection to every instrument, no complex modulation matrix, no key-sync or delay controls, no tempo sync, and no changes to the 303 or TR-909 in this phase.

## Status

Architecture decision recorded. This document does not claim that the shared module has been implemented or that FM6 LFO behavior is complete.

## Implementation progress — 2026-12-17

- Added the instrument-agnostic DSP utility in `firmware/src/dsp/lfo.h`.
- Each consumer owns its own phase, rate, depth, waveform, destination and enable state. The module itself has no instrument, UI, sequencer or FX dependency.
- The rate range is 0.05..12.75 Hz; phase is advanced per sample so arbitrary render chunking does not change the result.
- Sine uses the existing bounded fast-math implementation; Triangle and Square are fixed-point. Output is bipolar Q15.
- Disabled and Depth=0 return exact zero. Configuration changes preserve phase; initialization resets it.
- Added `tests/host/lfo_test.c` and wired it into `tests/run_tests.sh`.
- This commit adds and tests the reusable primitive only. FM6 has not yet been connected to it; the existing FM6 patch LFO remains in the audio path until the dedicated FM6 adapter change is implemented and reference-tested.
- CI validation for commit `be48dc9e16b8a4ff52c9056e2c4e462c9f7f34bd` is pending.

## FM6 integration — 2026-12-17

- FM6 now owns an independent `x0x_lfo_t` modulation instance. The original Felucca patch LFO remains intact and continues to drive its native pitch/amplitude sensitivity, delay, key-sync and six waveform modes.
- The new LFO is an additive performance-modulation layer, disabled by default. Its configuration API is `fm6_mod_lfo_set()`; it does not mutate the stored FM6 patch.
- Its phase advances per audio sample and its value is held on the FM6 part's existing 32-sample control boundary. This keeps it independent of host render chunk sizes and individual voice frame offsets.
- Pitch destination adds a bounded bipolar log-frequency offset (up to ±1 octave at Depth 127). Timbre destination adds the corresponding bipolar log-level offset to FM operators only; carriers are not directly level-modulated by this destination.
- Depth=0 is tested sample-for-sample against a separate instance with the modulation layer absent. Pitch and Timbre are both tested to change output on an algorithm with active modulators. Chunked and contiguous rendering are compared.
- Direct low-level voice/frame tests pass explicit zero offsets, preserving their reference assumptions.
- Host DSP CI passed for commit `fd55dfd3ff623797e12c4fec4c4b4d9c5f591a36`. Emulator and firmware build/regression are still being checked. UI controls and device listening are not yet complete.
## Validation update — 2026-12-17

- Full firmware build and complete `tests/run_tests.sh` regression passed on source commit `fd55dfd3ff623797e12c4fec4c4b4d9c5f591a36`.
- FM6 DSP host and FM-1 browser emulator workflow passed.
- Target build: app image 359,428 B; RAM `.data + .bss` 97,788 / 98,304 B (516 B free); DSP pool 335,688 / 344,064 B (8,376 B free).
- Flash package: 609,682 B, target identity `FM-1_900`, SHA-256 `171a5499c8a5ab5f34d1b3d59275ed309083ef48db36256a43507336d0e52e86`.
- The LFO is still not exposed through project persistence/UI and has not been auditioned on physical FM-1 hardware. This package is a verified integration build, not proof of device-level sound quality.


## FM6 controls and project persistence — 2026-12-17

The earlier status above records the state before the FM6 application integration. It is superseded by the following implementation update:

- `sound_t` now stores Rate, Depth, Wave and Destination as four appended bytes. Factory/default sound initializes Rate=64, Depth=0, Sine, Pitch.
- `load_sound()` accepts the previous payload sizes. Legacy projects receive the disabled defaults; the shorter pre-SLOT/OWN formats preserve their resolved patch as OWN. The object is marked for rewrite on the next save.
- The UI exposes a separate `MOD LFO` page. The original Felucca `LFO` page is unchanged.
- UI changes publish a complete configuration through `C_FLFO` in the audio command queue; the audio-side consumer calls `fm6_mod_lfo_set()`. The UI does not write DSP state directly.
- `tests/host/fm6_engine_wiring_test.py` now guards the queue, UI, sound fields and legacy migration seams.
- Automated compilation/regression for these latest integration commits and physical FM-1 audition are not yet confirmed. The feature must not be described as validated until the full host tests, target build, memory report and emulator workflow pass.


## 2026-12-17 — CI status after UI wiring

The corrected MOD LFO UI getter/setter and the full host/emulator workflow passed on `693d60b226d7feac4627ec1f90ae47d469695561` (Actions run `50077678690`; both `host` and `emulator-ui` jobs successful). The host job ran the static engine-wiring guard; the emulator job built the browser emulator and passed its reference test. The firmware build-and-attest workflow for that commit (run `50077679421`) was cancelled before jobs started. The later HEAD `12757c4657a6718070230ae311bead188bce186e` contains documentation-only changes and has no Actions run. Therefore target compilation, RAM/POOL measurements, package generation and physical FM-1 validation remain unverified. Do not publish the earlier DSP-only `.fwsc` as the integrated build.
