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
