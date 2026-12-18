# FM6 sequencer transfer audit

Date: 2026-12-18
Repository: `glitch1981-cmyk/fm1-x0x`
Branch: `work`

## Goal

Make FM6 use the established 303 sequencer workflow and timing behavior without replacing FM6's six-note-per-step chord capability or changing the 303/TR-909 sound engines.

This is a source audit and implementation plan. No sequencer or DSP code is changed by this document.

## Findings

### 1. The timing engine is already shared

`firmware/src/seq/sequencer.c` drives 909, 303 and FM6 from the same sample-accurate event loop:

- independent part position, length, rate, direction and swing timing;
- forward, reverse, ping-pong and random playback;
- per-part pattern cues, song playback/recording and MIDI clock/transport;
- motion lanes and step callbacks;
- FM6 note-on/note-off events routed through the same audio engine sink.

The FM6 part is `TRK_FM6`; its pattern is stored in `pattern_t.fm6`. Therefore a second sequencer or a new clock is neither needed nor desirable.

### 2. The FM6 step data model is narrower than the 303 model

303 uses `bstep_t`:
- note;
- REST / NOTE / TIE gate;
- per-step accent;
- slide into the next step.

FM6 uses `fm6_step_t`:
- up to six note slots (a chord);
- one velocity for the chord;
- one gate fraction for the chord.

Both parts already have independent 64-step length, rate, direction and transpose settings. FM6's six-note chord representation must be retained.

### 3. Current FM6 playback behavior

`fire_fm6()` releases the previous chord at every step, then starts the next chord and schedules note-off from the step gate fraction (default 192/255).

Consequences:
- a chord cannot continue across a TIE step;
- there is no legato transition between adjacent steps;
- FM6 has no per-step accent flag; velocity is shared by the whole chord;
- the sequencer's shared timing features are present, but the 303's note articulation semantics are not.

A literal copy of 303 slide behavior is not automatically appropriate for FM synthesis. FM6 note glide/portamento must not be invented without confirming that the underlying engine supports a musically correct transition. The first parity target is reliable NOTE / REST / TIE gate behavior and per-step velocity/accent.

### 4. Current UI is a separate chord editor, not the 303 live workflow

In `ui.c`:
- 303 step press creates/previews a note; tap toggles it off; holding a step allows edits; pressing a later step while holding can write a tie/length.
- FM6 step press selects a chord slot and creates a default C4 note if empty; tap removes the selected slot.
- FM6 live recording writes keyboard notes into the current sequencer step, filling up to six chord slots.
- FM6 has a dedicated chord-slot display and step/chord selection behavior.

This is useful for chord editing but does not provide the same straightforward 303 step-entry and articulation workflow. The UI should be unified around the 303 interaction grammar while preserving FM6's chord-slot editing as an additional operation.

## Accepted implementation direction

1. Keep the existing common sample-accurate sequencer, part clock, pattern/song model and audio command queue. Do not create a second FM6 sequencer.
2. Keep six FM6 note slots per step and retain the current chord preview/record capability.
3. Extend FM6 step metadata with a backward-compatible articulation representation for REST / NOTE / TIE, plus per-step velocity (or accent mapped to velocity). Do not repurpose existing note, velocity or gate fields.
4. Change FM6 event handling so TIE sustains the prior chord without retriggering; REST releases; NOTE triggers the new chord. Define deterministic behavior for changed chord tones at a tie boundary and test it.
5. Add a 303-style step workflow to FM6: tap to toggle a step, hold to edit, live record to the step under the playhead, and a clear visible indication of held/tied steps. Keep chord slot selection available as a secondary edit mode.
6. Reuse existing FM6 length/rate/direction/transpose, pattern cue, song, swing, motion and MIDI transport behavior. Do not fork these controls.
7. Keep 303 and TR-909 DSP paths unchanged. Any shared sequencer change must pass existing 303 and 909 scenario/golden tests.
8. Add project migration tests before changing the serialized pattern layout. Old projects must load with the current FM6 gate behavior and default NOTE/REST interpretation; no existing chord may be lost.
9. Add sequencer tests for FM6 NOTE, REST, TIE, gate expiry, chord changes, mute, reverse/ping-pong/random direction, swing, pattern switch, song playback and MIDI note-off cleanup.
10. Build and measure target RAM/POOL before producing a flashable package. The current target has very little static RAM headroom; no unmeasured static buffers or large per-step tables.

## Immediate next implementation step

Inspect project serialization/versioning and all FM6 pattern editing tests, then add a format-safe FM6 articulation field with migration coverage. Only after that should `fire_fm6()` and the UI be changed. Do not change FM6 synthesis or LFO while doing this sequencer work.

## Validation boundary

This audit is based on the current `work` source:
- `firmware/src/seq/sequencer.h`, `sequencer.c`, `pattern.h`, `pattern.c`;
- `firmware/src/app/engine.c`, `engine.h`, `ui.c`.

No code tests or target build were run as part of this documentation-only audit. No firmware artifact is produced or approved by this entry.


## Serialization and test-path follow-up

The project stream stores the raw `pattern_t[NPAT]` bytes as one compressed stream, with an exact raw-length check on load. Growing `fm6_step_t` would therefore change the stream length and require an explicit pattern-stream migration; the sound-object length migration does not cover patterns.

A safer representation is available without changing the pattern ABI: FM6 velocity is already an unsigned byte, while actual MIDI velocity is clamped to 0..127. Reserve bit 7 of the existing per-step velocity byte as an FM6 TIE marker and use bits 0..6 as velocity. This keeps `sizeof(fm6_step_t)`, `sizeof(pattern_t)`, and the packed stream length unchanged. Existing projects have velocity values in the MIDI range and therefore load as NOTE steps without migration. Empty chord slots continue to represent REST unless the TIE marker is set.

Before implementation, verify all writers/readers of `fm6_step_t.velocity` and clamp/mask the value at every boundary. The tie marker must never be sent as MIDI velocity. Keep the gate byte as the existing 1..255 gate fraction for NOTE steps.

Existing automated test target: `tests/host/seq_test.c`, which already covers FM6 chord gate/stop and mute/song behavior, and 303 NOTE/REST/TIE/ACCENT/SLIDE semantics. Extend this same sequencer test with FM6 tie cases:
- NOTE followed by TIE: no note-off / note-on at the tie boundary; note-off at the first later REST or gate expiry according to the defined gate policy.
- TIE after REST: behaves as a fresh NOTE or is rejected consistently; choose and document one rule.
- TIE with a different chord payload: payload is ignored for the tie step (no silent chord replacement).
- velocity bit 7 is stripped before every FM6 note-on and MIDI note-on.
- Stop, mute, pattern change and transport sync release all held FM6 notes exactly once.

UI test target: existing FM6 chord tests in the host emulator should continue to pass. Add tests for a held FM6 step becoming a TIE to the next step and for a tap clearing a TIE without deleting the chord in the preceding step.

The first code patch should be limited to `pattern.h` definitions, `sequencer.c::fire_fm6()`, the FM6 step editing/clear helpers in `ui.c`, and `seq_test.c`. Do not modify the DSP engine, shared LFO, 303, TR-909 or global project format.


## Implementation progress (2026-12-18)

The first code slice is now committed on `work`:

- `pattern.h`: `FM6_STEP_TIE` reserves velocity bit 7; `FM6_STEP_VELOCITY_MASK` preserves the 0..127 velocity. `fm6_step_t` remains 8 bytes.
- `sequencer.c::fire_fm6()`: a NOTE looks ahead for a TIE and suppresses its short gate; TIE carries the sounding chord without retriggering; the next NOTE or REST releases/replaces it. If playback begins on a TIE with no active chord, the chord stored in that step is used as a fallback.
- `ui.c`: holding an FM6 chord step and pressing a later step writes a copied chord tail marked TIE; tapping a TIE clears that tied step; the step grid marks TIE as `T`. The velocity editor masks bit 7 and preserves the marker when editing velocity.
- `tests/host/seq_test.c`: added NOTE -> TIE -> REST coverage, velocity masking, fallback-on-TIE coverage, and an 8-byte step-size assertion.

Commits:
- `6a48938` pattern marker;
- `8d1ad0f` playback;
- `0bbe6bb` initial articulation test;
- `fdac143` UI tie workflow;
- `01d4685` velocity-editor compatibility;
- `73eecd9` fallback and size tests.

## Validation status

Source changes and commit diffs have been reviewed. The GitHub Actions lookup for the latest UI commit returned no workflow runs, and no local target build or host test execution was available in this session. Therefore the new code is committed but **not yet test-verified or device-verified**. Do not package it as a flashable firmware yet.

Next validation:
1. Run `tests/run_tests.sh` and the host UI/scenario suite.
2. Fix any compiler/test regressions before proceeding.
3. Measure FM-1 RAM and firmware image size.
4. Test step entry, tie shortening, velocity editing, mute/stop and pattern switching on the physical FM-1.
5. Only then continue with shared LFO integration and final FM6 UI polish.


## Follow-up review: random direction (2026-12-18)

Static review found that the original TIE gate look-ahead used `next_pos(..., commit=0)`, which deliberately cannot predict a random destination. This could let a NOTE gate expire before a randomly selected TIE step.

Correction committed:
- FM6 now preselects and caches its exact next random destination in the FM6 track's otherwise-unused `held_note` runtime byte.
- The normal random step advance consumes that cached destination, so the RNG sequence is not advanced twice.
- The cache is invalidated on pattern restart, top-level transport start, sync, and stop.
- Bass tracks retain their existing use of `held_note`; the cache path is restricted to `TRK_FM6`.
- A host regression case marks the deterministic first random destination as TIE and checks that the chord is not released at its short gate.

Commits:
- `61c684d` random destination cache;
- `83b61cf` random-direction TIE regression test;
- `c01890c` cache invalidation on transport/pattern resets.

This correction has been reviewed from the committed source, but it has not been compiled or executed locally. GitHub reports no workflow run and no commit status checks for the branch head. The full `tests/run_tests.sh`, simulator scenarios, firmware build, RAM measurement, and FM-1 hardware test remain outstanding.


## CI verification and follow-up source audit (2026-12-18)

The current branch head `57f4374258252a80adcf61620049f619288cba4d` was verified by GitHub Actions:

- `FM6 DSP host tests`, run `50298974369`: both `host` and `emulator-ui` jobs completed successfully. The emulator job built the host reference and FM-1 browser emulator with Emscripten.
- `Build and attest firmware`, run `50298974951`: firmware build, repository test command, checksum generation, provenance attestation and verification all completed successfully. The release-only publish step was skipped because this was a branch push, not a release tag.

Additional source review:

- FM6's TIE editor follows the same forward-only, within-pattern gesture as the 303 editor. It copies the six-note chord, velocity and gate into each tied tail step; shortening clears only the trailing TIE markers. Existing target steps in the selected span are intentionally replaced by the tied tail, matching the 303 editor's overwrite behavior.
- FM6 playback looks ahead using the part's active direction. Random direction uses the cached exact destination; cached destinations are normalized against the current (possibly edited) loop length. `seq_part_len()` clamps the effective length to 1..NSTEPS, so the modulo operation has a nonzero divisor.
- The FM6 random look-ahead cache is invalidated on pattern restart, top-level Start, Sync and Stop. Stop, Sync and pattern changes release held FM6 notes through the common release helper.
- The TIE marker remains confined to velocity bit 7; note-on velocity is masked to 7 bits. The FM6 step remains 8 bytes, preserving the existing raw pattern serialization size.
- The 303 and FM6 still use the same sequencer event loop. No 909/303 DSP code or shared LFO code was changed in this work.

Remaining validation boundary:

- Automated CI now verifies the current source, browser emulator build, target firmware build and repository test command.
- This does not establish physical FM-1 behavior. No device test has been performed in this session.
- Dedicated scenario coverage is still desirable for FM6 TIE chains under reverse/ping-pong playback, pattern wrap/cue transitions, live edits while a chord is held, and UI key gesture/selection behavior. Do not treat these untested interaction combinations as device-verified.
- No new DSP or LFO work should begin until the remaining sequencer behavior and the FM6 live UI workflow have been checked.


## Direction, live-edit and pattern-cue regression coverage (2026-12-18)

Added a focused host-test group for the remaining playback combinations:

- Reverse playback: NOTE -> TIE -> REST in reverse step order; confirms the short NOTE gate is suppressed until REST.
- Ping-pong playback: NOTE -> TIE -> TIE across the turn and back; confirms the chord survives the reverse leg and retriggers only when the sequence returns to the NOTE step.
- Live edit: clearing the upcoming TIE marker to REST while the NOTE is sounding; confirms the next edited step releases the chord.
- Pattern cue: a queued pattern switch at the shared 909 bar boundary; confirms FM6 follows the cue and the restart path releases a chord held through TIE.

These are new regression assertions only. They have not yet been executed at the time of this commit; CI must pass before treating them as verified. The physical FM-1 remains untested.


### Regression-test correction

The first CI execution exposed a setup error in the new cue test, not a sequencer assertion failure: the test queued the cue before `seq_start()`, but the top-level start intentionally consumes pending cues immediately. The test now starts playback, allows the current pattern's first event to fire, then queues the cue for the next bar. The corrected test is committed separately and must pass CI before this scenario is marked verified.


### FM6 live UI gesture regression added

The browser-emulator scenario now exercises the actual FM6 step-key gesture: hold a NOTE step, press the following step to write a copied TIE tail, then tap that TIE step to clear the tail without deleting the source chord. It checks the stored chord note and TIE metadata through the emulator's host-test accessors. This test was added after the host sequencer run passed; it is awaiting the next emulator-ui CI result.
