# Dark Generator integration plan

Status: integration work branch; prototype remains isolated and `main` is untouched.

## Goal

Replace the BREAK part's sample-loop playback with the in-house Dark Generator: a deterministic 16-step industrial percussion generator and a lightweight real-time percussion synthesizer. Keep the existing fifth-part slot, sequencer clock, mute, mixer, FX sends, meters, MIDI channel, and project/pattern workflow.

## Existing implementation

- `firmware/src/dsp/darkgen.c/.h`: deterministic pattern generation, step locks, evolution.
- `firmware/src/dsp/darkgen_audio.c/.h`: five-voice mono percussion synthesis.
- Host tests cover repeatability, locked steps, evolution-off, output bounds, and microtiming.

## Integration sequence

1. **Sequencer and audio engine**
   - Keep BREAK as the fifth part and use its existing 16-step enable mask.
   - Generate/evolve a 16-step pattern at bar boundaries from that pattern's saved settings and seed.
   - Trigger the generated step from the existing sequencer callback.
   - Render the synth into the existing BREAK scratch buffer and retain the normal mixer, FX sends, meter, mute, and transport behavior.
   - Keep rendering bounded: no allocation, file access, or blocking work in the audio ISR.

2. **Pattern persistence**
   - Store generator settings and seed in the existing BREAK pattern storage footprint where possible.
   - Avoid changing the serialized pattern size until the old-project compatibility path is verified.
   - Ensure pattern copy, clear, undo/redo, and project save/load preserve generator settings.

3. **FM-1 controls**
   - Replace loop/slice controls with Density, Complexity, Groove, Evolution and sound-shaping controls.
   - Keep the 16 white keys as step enable/disable.
   - Keep the four generator controls on the DARK GEN page and the white keys as the 16-step enable mask. The retired BREAK slice/live-loop black-key behavior is not part of the new generator.

4. **Validation**
   - Run the two Dark Generator host tests and the full host test suite.
   - Run the host firmware build and inspect memory/performance impact.
   - Only after those pass, build the AC79/Felucca firmware package.
   - Device flashing and real-hardware audio/performance checks remain a separate final gate.

## Safety constraints

- Do not modify `main`.
- Do not merge this branch or publish a release firmware until host tests, firmware build, and hardware validation are complete.
- Preserve a clean path back to the existing BREAK implementation until the new engine is verified.


## Implementation checkpoint (2026-12-04)

- Connected `s_brk` to the existing BREAK sequencer callback. It generates the initial 16-step pattern on step 0, applies evolution on subsequent bars, respects the sequencer's per-step enable/mute state, and triggers the selected precomputed step.
- Replaced the BREAK render call in `core2_job` with `darkgen_audio_render`, retaining the existing BREAK scratch buffer, profiling stage, part mixer, FX sends, and meter path.
- Initialized the generator and audio state in `engine_init`.
- Added `darkgen.c` and `darkgen_audio.c` to the target firmware's optimized DSP compilation list and linked them into the host engine/MIDI test command.
- The legacy Breaks object and loop/UI APIs are intentionally still present as temporary compatibility scaffolding. The visible BREAK UI still describes loop/slice controls and is NOT yet migrated; those controls are not a finished interface for this prototype.
- Tests and firmware build have NOT yet been executed in this environment. The next gate is host compilation/test execution, followed by parameter/storage migration and the BREAK UI replacement. No installable firmware is claimed.

## Storage audit (2026-12-04)

- `pattern_t` is serialized as a raw contiguous region of `project_t` in the packed project stream. Changing `brkpart_t` size would change the stream's raw layout and is not safe as a casual field addition.
- The current `brkpart_t` footprint is fixed at: `steps`, `set[BRK_NSET]` (12 bytes), `slot_a/slot_b`, `rsv[2]`, and `slice[16]`. The older format-1 converter explicitly copies the legacy BREAK fields and leaves the new tail at defaults.
- Existing BREAK UI still reads/writes `set[]`, loop slots, and per-step slices. Reusing those bytes for Dark Generator settings before replacing those controls would cause live UI edits to overwrite generator state.
- Safe migration direction: keep `brkpart_t` size unchanged; replace the BREAK UI/API use first; then assign a version marker in `rsv[2]` and a documented byte layout for Density, Complexity, Groove, Evolution, and the per-pattern seed. Add a migration pass for old format-2 patterns (marker absent) and explicitly mark format-1 converted patterns as legacy before migration.
- The current feature branch now uses `set[0..7]` and `rsv[0..1]` for Dark Generator controls, seed and marker/version without changing the serialized footprint. Migration is implemented; compatibility still requires host tests.

## Pattern-switching review

- The runtime bank now owns 32 independently seeded pattern states, each with two generated buffers.
- Pattern cues, chain and Song Mode update `seq.ppat[TRK_BRK]` at the bar boundary. The BREAK callback latches the selected pattern and active buffer at step 0, so the remainder of a bar cannot jump to another pattern.
- At step 8 the callback requests evolution; the main loop evolves a buffer that is not being read by audio and publishes its index. The audio side sees that buffer only at the next step 0.
- A second-buffer race was found during static review: after a mid-bar publish, the previously latched buffer can become the inactive buffer while audio still reads it. The service now defers any further rebuild for that playing pattern until step 0 has latched the newly active buffer. A host regression test covers this sequence; it has not yet been run.
- A stopped-transport edge case was also found: the bank could retain a stale pattern/buffer latch and defer a second edit forever because no next step zero would arrive. The bank now uses a no-pattern sentinel until playback starts and releases the latch from the BREAK stop callback. If Continue resumes mid-bar, the first callback relatches the current pattern safely. Host tests cover repeated edits while stopped, stopping with a pending rebuild, and mid-bar resume; they have not yet been run.
- The per-pattern runtime transition is implemented, but its host tests remain unexecuted and the configuration is not yet persisted or exposed in the UI.

## Whole-instrument integration gate

Source-level integration is progressing, but it is not yet a release candidate:

1. **Pattern identity:** the 32-pattern runtime bank and step-0 buffer latch are implemented. Sequencer-level regression coverage is still needed for cues, chain, Song Mode, repeated switches, stop/restart and bar boundaries.
2. **UI and storage:** the old loop/slice pages have been replaced by Dark Generator controls and generated-lane visualization. Four controls and a per-pattern seed now use reserved bytes in the unchanged BREAK payload; format-1 and unmarked format-2 migration are implemented. These changes still need a successful host build/test run.
3. **Audio-state continuity:** one shared `darkgen_audio_t` intentionally preserves tails and pending ratchets across pattern changes. Confirm this with audio tests; generated microtiming is not yet proven to reach the renderer.
4. **Target resources:** verify `X0X_POOL` capacity, exact AC79 memory layout, audio CPU budget and two-core behavior in the real firmware build.
5. **Regression coverage:** expand tests for cues/chain/song transitions, BREAK mute/step mask, MIDI, FX, mixer, 909/808/303, undo, save/load and backup/restore.

The release workflow has been edited to include pushes to `dark-generator-integration` as a trigger, in addition to version tags and manual dispatch. GitHub currently reports zero workflow runs for this branch, so the trigger is not yet verified and no successful CI run or firmware build is recorded.

## Per-pattern runtime bank checkpoint

Implemented on the feature branch:

- Added `darkgen_bank_t`: 32 independent configurations and two generated buffers per pattern.
- Each pattern receives a deterministic seed derived from the project-level base seed and its pattern index.
- The BREAK callback latches both the selected pattern ID and its active buffer at step 0. A pattern change during a bar cannot redirect the remaining steps.
- At step 8, the callback raises a byte-sized request. The main loop copies/evolves only the inactive buffer and publishes it with a byte-sized active index. The audio side sees the new version at the next step 0.
- Added a host test covering independent seeds, no in-place mutation of the playing buffer, bar-boundary pattern switching, deterministic replay, and deferral of a second rebuild while the previous buffer is still latched by audio.
- Added the new DSP unit to the firmware build list and host test runner.

Current limits (not yet solved):

- Density, Complexity, Groove, Evolution and seed are now stored per pattern and exposed on the replacement DARK GEN page. The migration and UI code are committed, but not yet compiled or exercised by tests.
- The existing audio synthesizer remains shared across patterns so tails and pending ratchets are not reset by a pattern switch. This behavior still needs explicit audio tests.
- The bank adds approximately 4.8 KB of static state (exact target layout depends on compiler ABI); verify the AC79 memory map and pool budget in the firmware build.
- Host regression tests for the runtime bank and storage migration have been added but not executed in this environment. No firmware build or hardware test is claimed.
- Sequencer coverage now records the BREAK pattern identity delivered to its callback and checks a part cue at the next bar plus Song Mode pattern changes. These tests are added but remain unexecuted.



## Legacy BREAK hold decoupling checkpoint

- The old `brk_hold` flag exists only to protect the retired sample-loop banks while the main loop rebuilds them.
- The Dark Generator callback, audio renderer and mixer no longer stop when those legacy loop banks are refreshed. This prevents a loop upload or pattern change from skipping a Dark Generator step-0 latch or interrupting a generated bar.
- Legacy BREAK loop APIs and UI remain in the tree for compatibility, but they no longer control the new generator's audio path.
- This is a source-level correction only. Host tests, target build, timing budget and hardware behavior remain unverified.


## Dark Generator controls and pattern storage checkpoint

Implemented on the feature branch:

- Replaced the old BREAK loop/slice pages with one `DARK GEN` page exposing Density, Complexity, Groove and Evolution (0–100).
- Kept the existing 16-step BREAK enable mask; white keys continue to enable/disable steps. Removed the old slice-pad/live-loop key behavior and replaced the old waveform display with five generated voice lanes and a per-step event count.
- Reused only the existing `brkpart_t` payload bytes: `set[0..3]` store the four controls, `set[4..7]` store a little-endian 32-bit seed, and `rsv[0..1]` store marker/version. The structure footprint remains 36 bytes; no project format bump or size change is made.
- Added migration for unmarked format-2 patterns and format-1 converted patterns. Older loop-generator settings are replaced by documented Dark Generator defaults; pattern steps and the rest of the project remain in place.
- Added engine synchronization after boot load, USB restore, factory reset, pattern copy and undo/redo. Parameter edits request a full buffer rebuild; the main loop prepares the inactive buffer and the audio side adopts it only at the next step 0.
- Added host regression coverage for the fixed storage footprint, migration defaults, deterministic seed storage and priority of config rebuild requests over step-8 evolution requests.

Still unverified:

- The host tests have been added but not executed here.
- AC79 firmware build, target memory/pool use, audio CPU budget and hardware operation are not verified.
- MIDI CC mapping for the retired loop-specific T_BRK controls is retained for compatibility but has not yet been redesigned for the four Dark Generator controls.
- The shared audio synth and actual microtiming behavior still need audio-path tests.


## Memory-map review

- `firmware/src/app/plat.h` places `X0X_POOL` objects in the linker `.pool` section.
- `firmware/app.ld` reserves `0x54000` bytes (336 KiB) for that pool.
- The Dark Generator bank is estimated at 4,930 bytes with the current C field layout (32 configs, 64 generated patterns, and byte-sized indices/requests).
- This estimate is not a substitute for the AC79 linker map: total pool occupancy and target build fit remain unverified.


## MIDI checkpoint (2026-12-05)

- BREAK-part CC 19–22 now map to Dark Generator Density, Complexity, Groove and Evolution (0–100).
- Incoming values update the BREAK pattern currently playing, not whichever pattern the UI happens to have selected.
- CC OUT and the controller snapshot send those four values back on the BREAK MIDI channel; values are scaled to/from 0–127.
- `tests/host/midicc_test.c` now checks the four mappings and round-trip scaling; expected mapped count is 129.
- `tests/host/darkgen_bank_test.c` now explicitly checks that the active pattern/buffer remains latched through a bar even if a different pattern ID is passed, and that the next bar picks the newly published buffer.
- Host tests and AC79 build remain unrun in this environment. Dark Generator motion-lane recording is not yet implemented; CC input changes the pattern value directly.

## Static audit checkpoint (2026-12-05)

- Corrected three inconsistent assertions in `darkgen_bank_test.c`: configured seeds are now compared independently of generated RNG tails after settings edits; the post-rebuild generation is checked on the newly active buffer; and the determinism check compares an independently generated expected pattern for the same seed/configuration, including the first evolution.
- This is a test correction based on source inspection only. The corrected test, the complete host suite, host firmware build, and AC79 target build have not yet been executed.
