# FM6 full Felucca comparison: reference harness investigation

Date: 2026-12-18
Target branch: work
X0X source under test: current `work` branch
Pinned Felucca source: `hugelton/Felucca@f5b8b5d84fa322ec662f8918d78701a7366345d9`
Pinned engine submodule: `hugelton/Felucca-Engines@9a304aac5b2c29b14f38b8c7777f2dea5531bb92`

## Result of source inspection

The existing `tests/host/fm6_upstream_core_test.c` is an independent reconstruction of the FM6 operator/algorithm kernel. It is valuable for bit-exact core validation, but it does not compile or execute Felucca's complete `eng_fm6.c` wrapper, the Felucca voice manager, or the `Felucca-Engines` host contract. It therefore cannot establish full instrument parity.

The pinned upstream `firmware/src/eng_fm6.c` confirms the full engine contract:

- Six voices per part, with per-voice state stored in the part engine-memory region.
- Felucca owns note allocation, voice lifecycle, ADSR scheduling, retrigger state preservation and amplitude ramps.
- The engine declares `ownenv = 1` and uses `done()` to retire voices after the carrier envelopes have completed.
- The wrapper consumes the shared modulation context: `m->pitch16` and `m->fine` for pitch; `m->shape` for feedback; `m->cutoff` plus the part's MLVL parameter for modulator level.
- The original UI exposes eight EDIT parameters: ALG, FB, MLVL, MRAT, MEG, VMOD, DTUN and SLOT.
- SLOT supports F1-F8, OWN and B1-B32 when the flash voice bank is available.
- Felucca's voice manager applies a special per-voice gain factor in UNISON mode.

The pinned `Felucca-Engines/src/felucca_engine.h` specifies the host contract. On retrigger, the host restores phase and selected engine state according to `engine_t.keep`; render adds samples to the shared output; the host supplies `vmod_t` pitch, amplitude ramp, cutoff and shape values. The original FM6 core explicitly delegates controllers and modulation-matrix work to the host.

## Concrete X0X differences to measure

The current X0X adapter uses a local six-slot allocator and local voice lifecycle. It has no full implementation of the Felucca `vmod_t` modulation-matrix contract. It also does not expose the original UNISON voice-mode gain behavior. The local fresh-note 32-sample ramp and retrigger path need comparison against the actual Felucca host voice manager, not assumptions based on the core kernel.

The original Felucca wrapper's SLOT bank behavior is broader than the current X0X F1-F8/OWN handling: B1-B32 require the upstream flash-bank store and its persistence semantics. This remains a known feature gap unless deliberately implemented or explicitly excluded.

The shared simplified LFO remains an approved intentional replacement for the original per-patch FM6 LFO. That approved change must be isolated from the remaining non-LFO modulation routes; it is not evidence that PIT/SHP/FLT matrix routing can be dropped.

## Harness architecture

Do not compare the independently reconstructed core again and call it full-engine parity. The next harness must execute the pinned original engine wrapper and the X0X adapter from the same deterministic test vectors.

Recommended reproducible approach:

1. In CI, check out Felucca at the exact pinned commit and initialize `firmware/engines` at the exact pinned submodule commit.
2. Build a small upstream host fixture using Felucca's own host definitions, generated tables, `felucca_engine.h`, `dsp.c` and `eng_fm6.c`. Reuse the original host simulation/voice manager rather than reimplementing its allocation and envelope rules.
3. Build a matching X0X fixture around `fm6_init/patch_set/note_on/note_off/render`.
4. Feed both fixtures identical 155-byte patches, sample rate, note/velocity events, control changes and render boundaries. Keep the native engine LFO disabled or neutral for baseline comparison; separately test the intentionally approved shared-LFO behavior.
5. Export per-sample mono output and event/state checkpoints. Compare peak, RMS, DC, first divergent sample, normalized error and release duration. Record expected differences where the two host architectures intentionally differ.
6. Cover all 32 algorithms, factory patches, note-on from silence, held retrigger, note-off/release, six-note chords, seventh-note allocation/steal, same-note retrigger, pitch bend/fine, cutoff/shape modulation and POLY/UNISON behavior.
7. Only after the fixture proves which differences are real should the adapter be changed. Keep RAM/POOL budget checks in the same CI path.

## Important limits

- A waveform comparison must normalize the distinct host mix/output scales before interpreting gain differences.
- The upstream FM6 engine expects 32-sample control blocks. X0X's arbitrary-span scheduler must be tested both with full 32-sample frames and with events splitting frames.
- The reference test must report both the engine's raw contribution and the final X0X mix/FX/master contribution; otherwise master processing can hide or exaggerate a voice-level mismatch.
- A passing host comparison is not a physical FM-1 listening/controls test.

## Current status

This commit records source findings and the test design only. It does not change firmware behavior and does not claim that the full comparison harness has already been built or run.
