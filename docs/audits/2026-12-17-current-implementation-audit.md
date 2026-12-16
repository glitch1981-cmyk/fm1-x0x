# Current FM1-X0X FM6 implementation audit

Date: 2026-12-17
Repository: glitch1981-cmyk/fm1-x0x
Branch reviewed: work
Reviewed head: 5cc8686c4578aecbdd6748441405788f5d60d1bc
Upstream reference: hugelton/Felucca main at f5b8b5d84fa322ec662f8918d78701a7366345d9

## Verdict

The user's physical-device report remains the acceptance result: FM6 sounded dirty/distorted and the controls were inconvenient. A successful compile or isolated DSP unit test is not hardware acceptance. Do not issue another install package until the FM6 signal path is measured and the engine behavior is validated against the pinned upstream reference.

## Correction to the previous audit

### FM6 mixer default is NOT omitted

The earlier claim that FM6 defaults to a zero part level was incorrect. `engine_sound_defaults()` first iterates all `T_MIX` voices and all `MX_NPARAMS`; `engine_param(T_MIX, v, MX_LEVEL)` returns `MIX_P[MX_LEVEL].def == 100`. The later explicit overrides change only 909 to 75 and 303 to 74. FM6 therefore remains at 100. No mixer-default code change is justified.

## Confirmed FM6 integration gaps

### 1. The upstream FM6 macro layer is missing

Pinned upstream `firmware/src/eng_fm6.c` documents and implements eight controls over the 155-byte patch:
- ALG: algorithm override
- FB: feedback offset
- MLVL: modulator level offset
- MRAT: modulator coarse-ratio offset
- MEG: modulator envelope-rate offset
- VMOD: modulator velocity-sensitivity offset
- DTUN: carrier spread
- SLOT: factory / own / bank patch selection

The current X0X adapter `firmware/src/dsp/fm6.c` only copies/sanitizes the patch and renders voices. `fm6_begin_voice_frame()` always passes a zero detune array and zero modulator-level offset. The engine/UI currently expose factory patch selection but do not implement the full upstream macro layer. This is a confirmed functional mismatch, not yet proven to be the cause of the reported distortion.

### 2. Voice lifecycle and control cadence differ from upstream

Upstream's engine wrapper owns per-part macro-derived effective patches, a part LFO updated once per audio block, note lifecycle, pitch/modulation inputs, voice amplitude ramp and DC blocking. X0X has a custom adapter with its own 32-sample frame scheduler and part clock. Existing tests establish selected local invariants (chunk partitioning, voice allocation, patch publication), but do not establish equivalence to upstream output.

The next comparison must use the same patch, note, velocity, note-on/off sample positions, sample rate and render length, then compare raw samples and metrics (peak, RMS, DC, clipping). Preserve the original behavior unless a target-specific adaptation is measured and documented.

### 3. Output scaling and distortion source remain unresolved

X0X converts the FM6 Q24 render to float in `fm6_render()`, then sums it into the part mix, shared FX, master processing and 24-bit codec conversion. The current scalar is derived from Felucca's `VOICE_FS=24000`, but no golden-buffer comparison has validated the complete conversion against upstream's integer voice output and X0X's float mix convention.

Trace and measure these points independently:
1. each operator output and algorithm bus;
2. each voice sum and six-voice polyphonic sum;
3. DC blocker and Q24-to-float conversion;
4. part level/pan/sends;
5. FX and master compressor/limiter;
6. final clamp and 24-bit codec conversion.

Do not change the output scalar, mixer level, or master gain by ear. Identify the first stage where the waveform exceeds its expected range or diverges from the reference.

### 4. Existing tests are not an FM6 reference test

`tests/host/fm6_engine_test.c` checks local polyphony, finite output, chunk partition invariance, note events and patch publication. It does not render the pinned upstream engine or assert reference waveforms. The wiring test checks integration tokens, not audio correctness. A dedicated upstream-vs-X0X golden harness is required.

## Existing X0X signal path

In `engine.c`, FM6 renders to `fm6_buf`; the part's level/pan glides feed dry L/R, and the part sends feed the shared reverb/delay bus. `fxbus_process_st()` feeds `master_process_st()`; the final stage clamps float output and converts it to 24-bit integer samples. The FM6 part's default level is 100 and is initialized to unity by the square-law mixer mapping.

## Sequencer and UI scope

The current sequencer remains X0X-specific. Do not rewrite it while diagnosing FM6 unless an FM6 event-timing defect is demonstrated. Preserve the working TR-909 and single 303 paths.

The XOX UI cleanup plan is recorded separately in `docs/plans/2026-12-17-xox-fm1-interface.md`. UI changes should focus on making FM6 patch/algorithm/feedback and the four primary live controls visible and direct, while retaining the existing 909 and 303 workflows.

## Required work order

1. Pin and document the upstream Felucca commit (f5b8b5d84fa322ec662f8918d78701a7366345d) used for comparison.
2. Build a host reference harness for upstream `eng_fm6.c` + `fm6_core.c` and X0X `fm6.c`; compare matching factory patches, all 32 algorithms, notes, velocity, release and polyphony.
3. Trace the complete audio conversion/mix/FX/master chain and locate the first numerical divergence or clipping stage.
4. Port the upstream FM6 macro semantics and lifecycle where they materially affect sound/control; adapt only the platform boundary and arbitrary render spans.
5. Add regression tests for every corrected behavior and run the complete host suite plus target build.
6. Only then produce a new install package for the user's physical FM-1 test.

No claim of physical hardware testing is made by this audit.


## Additional critical mismatch found during follow-up

### 5. FM6 per-voice amplitude ramp is absent in X0X

The pinned upstream wrapper applies a per-voice amplitude envelope/ramp to every 32-sample block:
- `a = mulq15(m->amp0, k)`
- `da = (mulq15(m->amp1, k) - a) >> FM6_LG_N`
- each sample advances `a` and accumulates `(bus[i] - dc) * a >> 26`.

The X0X adapter's `fm6_render()` instead accumulates each voice as `(float)x * FM6_OUTPUT_SCALE` with a constant scale. There is no equivalent of upstream `m->amp0` / `m->amp1` in the X0X voice slot or frame. Velocity currently affects operator envelope scaling, but that is not equivalent to the upstream voice amplitude ramp, which also handles the shared voice envelope, note lifecycle transitions and the engine's level contract.

This is a confirmed behavioral mismatch and a priority for the reference harness. Do not simply add a guessed gain multiplier: determine what the X0X note/event model provides for note attack/release and map the upstream amp ramp semantics explicitly. Verify single-note and six-note peak/RMS against upstream.

### 6. The eight FM6 macros are not connected to the X0X engine contract

The current X0X public interface only publishes/copies a 155-byte patch and selects factory patches. Its sound structure stores that patch, but the current engine interface has no persistent macro state corresponding to Felucca's E0..E7 contract. The UI therefore cannot provide equivalent ALG/FB/MLVL/MRAT/MEG/VMOD/DTUN/SLOT controls merely by exposing more patch bytes.

Porting the macros requires a deliberate persisted control structure (including defaults and project serialization compatibility), an audio-safe publication mechanism, and mapping to the existing four live encoders/pages. Do not overload patch bytes or silently change existing project layouts.

## Updated immediate priorities

1. Golden render comparison including per-voice amplitude ramp, not just raw operator core.
2. Establish how X0X note events encode velocity, release, retrigger and voice stealing; map upstream amp ramp and note lifecycle to that contract.
3. Compare 1-voice and 6-voice output at matched patches/notes, measuring peak/RMS/DC and clipping at every stage.
4. Only then add macro state and UI controls with backward-compatible project defaults.


## Reference-ramp correction — 2026-12-17

The first X0X attack-ramp implementation and its unit test are **not yet an upstream-equivalence fix**. The test proves only the locally hard-coded sequence 0, +749 per sample, then 23999. Inspection of the pinned upstream eng_fm6.c shows the real contract is parameterized by the voice renderer's vmod_t:
- k = VOICE_FS for ordinary voice modes; UNISON uses VOICE_FS * 2 / 5.
- a = mulq15(m->amp0, k).
- da = (mulq15(m->amp1, k) - a) >> FM6_LG_N.
- Each output sample first advances a += da, then accumulates ((bus[i] - dc) * a) >> 26.

Consequences:
1. The ramp endpoints come from the upstream voice envelope (m->amp0 / m->amp1), not constants. A note may start, release, retrigger, or be stolen with endpoints other than 0 and 32767.
2. The scale depends on voice mode (UNISON differs), and upstream uses integer Q15 multiplication and a signed right-shift increment. The X0X constant 23999/749 model cannot claim equivalence for all cases.
3. Upstream advances the ramp before multiplying the current sample. The X0X implementation currently increments a per-sample accumulator but is only a simplified fresh-attack model.
4. Therefore test_upstream_voice_attack_ramp() is a local regression test for that simplified model, not a golden reference test. Keep it clearly labeled as such until replaced by tests that feed the same amp0/amp1 trajectories and voice mode into both implementations.

Immediate next task: inspect X0X note/voice event handling and derive the actual envelope trajectory supplied to FM6. Then implement a small host reference function using the exact upstream integer equations and compare sample-by-sample for fresh attack, held sustain, note-off/release, retrigger, voice steal, and UNISON if that mode is supported. Do not change the scalar or publish a firmware package on the strength of the simplified ramp test.


## Follow-up source trace: fresh attack versus retrigger — 2026-12-17

The preceding correction is refined by tracing upstream voice.c around voice_start() and the ownenv branch in track_render(). FM6 is an own-envelope engine: while its voice is active, upstream sets the outer engine envelope to 32767, so amp1 is 32767 (before optional LFO amplitude modulation / engine crossfade). On a genuinely fresh voice, voice_start() sets env_out to zero. Therefore the X0X 0 -> 23999 attack ramp is a valid model of the ordinary fresh FM6 attack when no outer amplitude modulation or engine crossfade is active.

The actual mismatch was the X0X note-on lifecycle: it always called fm6_voice_init(..., fresh=1) and reset amp_gain/amp_left, even when reusing a sounding slot. Upstream voice_start() distinguishes a sounding voice: it preserves env_out, and the FM6 note initializer preserves operator phases/gains/feedback/DC for a retrigger or steal. A fresh inactive slot resets these states. Upstream also reuses an active voice for the same note before choosing a free slot or stealing.

X0X has no Felucca track ADSR / vmod_t layer around FM6: engine.c sends note and velocity directly to fm6_note_on(), and fm6_render() feeds the part mixer. Thus the upstream outer-envelope details for LFO amp modulation and engine crossfade are not currently represented in X0X. They must be considered separately from the basic fresh-attack ramp.

Implementation committed after this trace: fm6_note_on() now prefers an active same-note slot, then a free slot, then the oldest active slot; it records whether the slot was live, preserves voice state and the current amp ramp on retrigger/steal, and only performs a fresh init / zero-to-full ramp for an inactive slot. Host coverage asserts same-note reuse and preservation of amp gain, ramp progress and committed operator phase. This still requires CI confirmation and further tests for six-voice stealing, note-off/release, and full upstream waveform equivalence.


## Target build pool margin — 2026-12-17

The target build reached post-link validation but failed the intentional pool safety margin: pool use was 335,880 B of 344,064 B, leaving 8,184 B against the required minimum 8,192 B. The linker itself completed; RAM .data+.bss was 96,952 B of 98,304 B. This is not a DSP compile error and the 8 KiB safety check must not be weakened.

The FM6 voice slots stored a 32-bit monotonically increasing age even though only six live voices are compared. Replaced the per-slot and part counters with 16-bit counters and signed 16-bit modular age comparisons. With at most six live voices, the age distance being compared is bounded far below 32768, so wrap-safe ordering is preserved. Added a host test that forces the counter across 65535 -> 0 and verifies the bass-protection / oldest-voice selection remains correct. This is a data-layout optimization, not an audio-level or pool-threshold workaround. Target build must be rerun to confirm actual pool headroom.


## Latest verification status — 2026-12-17

- Host workflow passed on `806cd014650aa4179a69aea0420766c0eb0a1039`; the age-wrap comparator correction is included.
- Host workflow passed again on `5cc8686c4578aecbdd6748441405788f5d60d1bc`, including the explicit assertion that a voice steal across the 16-bit age wrap updates the selected slot and counter correctly.
- Target build and the repository's full test command passed on intermediate commit `ae8fb4fc466b46f5dea68c7d7ed9420ecd4f4a0e`. This commit contains the compact 16-bit age fields that address the 8-byte pool-margin failure. The subsequent source change only corrects modular comparisons; no data-layout change. The run completed build, tests, checksum generation, provenance attestation and artifact upload; its verify job was still running at the time of this note.
- A target build for the exact current branch head `5cc8686c4578aecbdd6748441405788f5d60d1bc` is queued/running separately. Do not treat the intermediate artifact as a release candidate; wait for the exact-head run.
- The age-wrap test initially failed because one remaining released-voice comparison still used signed 32-bit subtraction. That comparison was changed to signed 16-bit modular subtraction, and the following host workflow passed. Keep the wrap test; do not revert it.

No new install package has been offered for physical FM-1 testing. The audio golden-reference comparison and the full FM6 macro layer remain outstanding.
