# Current FM1-X0X implementation audit

Date: 2026-12-17
Repository: glitch1981-cmyk/fm1-x0x
Branch reviewed: work
Reviewed head: 8040b96258a6db0e6dc7d2ff391e098358f79334

## Verdict

The current implementation must not be treated as a working FM-1 instrument. A successful firmware build is not functional acceptance. The user's physical-device report (FM6 dirty/distorted; controls and sequencer inconvenient) remains unresolved.

## Confirmed source-level defects / gaps

### 1. FM6 mixer level is omitted from factory defaults

In firmware/src/app/engine.c, engine_sound_defaults() zeroes the complete sound_t and explicitly sets the 909 and 303 mixer levels, but does not set s->v[T_MIX][PART_FM6][MX_LEVEL]. The resulting default is zero. engine_apply_sound() queues every mixer parameter, and render_sub() multiplies fm6_buf by mix_level[MIX_FM6]. Therefore the default project mutes FM6 at the part mixer unless the user raises its level manually.

This is a concrete initialization bug, not a hypothesis. Add a regression test that calls engine_sound_defaults() and asserts the FM6 mix level is intentionally nonzero, then verifies the applied level reaches the FM6 dry path.

### 2. FM6 is not the complete Felucca engine port

Current firmware/src/dsp/fm6.c plus fm6_voice*.h/fm6_lfo.h/fm6_part_clock.h is a custom adapter. Upstream firmware/src/eng_fm6.c is a complete engine wrapper around fm6_core.c and owns patch macros, voice lifecycle, note pitch/modulation, LFO cadence, and output ramp. Current X0X code has not yet established sample-for-sample equivalence with that complete path.

The current adapter passes zero detune and zero modulator level to fm6_voice_frame_begin(), and exposes patch/factory selection but not the original engine's eight FM6 macro controls (ALG, FB, MLVL, MRAT, MEG, VMOD, DTUN, SLOT). Some of these are intentionally not yet mapped, but the result is functionally incomplete compared with upstream.

### 3. Output conversion remains unverified

firmware/src/dsp/fm6.c hardcodes FM6_OUTPUT_SCALE using VOICE_FS=24000 and converts the internal Q24 render to float. The X0X audio engine runs at FS=44100. This conversion and the frequency/table-rate assumptions have not been validated against an upstream golden render at the actual target sample rate. Do not adjust the scalar by ear; establish the source integer range and compare buffers.

### 4. Sequencer has not been rebased on Felucca

firmware/src/seq/sequencer.c is still the X0X-specific scheduler. It is not upstream Felucca seq.c and has not yet been validated against Felucca's transport/event semantics. Existing host tests cover selected cases, not full timing equivalence, sample offsets, gate/tie/retrigger interactions, and physical control workflow.

## CI / branch state

The branch head is 8040b962 (documentation-only commit). The latest successful firmware workflow found for branch work was run 49883628128 on commit 10864704, not on the reviewed head. The current head has not been shown to have a fresh firmware package build. Even that earlier green build did not validate audio quality on hardware.

## Next required work

1. Add the missing FM6 default mixer level and a host regression test.
2. Build a host golden-reference harness using the pinned upstream Felucca fm6_core.c + eng_fm6.c behavior; compare waveforms, peak/RMS/DC, and clipping for factory patches and all 32 algorithms.
3. Confirm exact FM1 audio sample rate and upstream voice-rate assumptions; trace operator -> voice -> poly sum -> part mixer -> FX/master -> codec.
4. Only after the FM6 engine matches, port Felucca transport/event scheduling semantics into the X0X three-part model and test note offsets, gates, ties, retriggers, swing, start/stop, and external clock.
5. Keep 808, Break, and the removed second 303 out; do not change the remaining 909/303 while diagnosing FM6.

No new firmware release until these gates pass.
