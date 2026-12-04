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
   - Reassign the eight black keys as direct audition pads for generator voices.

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
- Do not repurpose storage fields or alter the serialized layout until the migration and pattern-switch behavior are implemented and tested.

## Pattern-switching review

- The current prototype owns one global generated pattern and one global configuration. It therefore does not yet provide independent generator settings or deterministic starting seeds per sequencer pattern.
- Pattern cues/song transitions update `seq.ppat[TRK_BRK]` at the bar boundary in the audio callback. A future main-loop service must detect that pattern change and prepare the matching generator state without generating inside the audio callback.
- The transition policy must be explicit and tested: keep the current immutable bar buffer until a newly selected pattern has been prepared, then publish the new pattern at a safe bar boundary. Do not let the main loop overwrite the buffer currently read by the audio core.
- This is part of the storage/UI migration gate; the current global-default prototype is not yet complete for pattern/song use.

## Whole-instrument integration gate

The source review found that this prototype must not advance to UI replacement yet:

1. **Pattern identity:** the BREAK callback currently ignores its `bar` argument and reads one global generated pattern. The sequencer has 32 patterns and can change `seq.ppat[TRK_BRK]` at bar boundaries (cues, chain, Song Mode). The generator must maintain independent deterministic state for each pattern, and switching must publish the selected pattern only when its prepared buffer is ready.
2. **Legacy BREAK controls:** `ui.c` still exposes the old loop/slice editor and `engine_brk_*` APIs. Those controls currently address the retained `breaks_t` object, while the render path is already using Dark Generator. This is a known incomplete transition, not a finished UI.
3. **Audio-state continuity:** the audio synthesizer is currently one shared `darkgen_audio_t`. Pattern changes should not unexpectedly reset tails or stomp pending ratchets; define and test the intended continuity before changing it.
4. **Storage migration:** keep the packed `pattern_t` footprint fixed. Any reuse of the BREAK bytes needs a marker/default migration for old projects, including format-1 conversion.
5. **Regression coverage:** add host tests for 32-pattern selection, cue/chain/song transitions, repeatable seeds, buffer publication at bar boundaries, BREAK mute/step mask, and preservation of 909/808/303, MIDI, FX, mixer, undo, save/load, and backup/restore scenarios.

The repository's release workflow runs build plus `tests/run_tests.sh` only via manual dispatch or version tags. A push to this feature branch does not run it automatically. No successful CI run or firmware build is currently recorded for this branch.

## Per-pattern runtime bank checkpoint

Implemented on the feature branch:

- Added `darkgen_bank_t`: 32 independent configurations and two generated buffers per pattern.
- Each pattern receives a deterministic seed derived from the project-level base seed and its pattern index.
- The BREAK callback latches both the selected pattern ID and its active buffer at step 0. A pattern change during a bar cannot redirect the remaining steps.
- At step 8, the callback raises a byte-sized request. The main loop copies/evolves only the inactive buffer and publishes it with a byte-sized active index. The audio side sees the new version at the next step 0.
- Added a host test covering independent seeds, no in-place mutation of the playing buffer, bar-boundary pattern switching, and deterministic replay.
- Added the new DSP unit to the firmware build list and host test runner.

Current limits (not yet solved):

- The 32 per-pattern configurations are runtime defaults only. Density, Complexity, Groove, Evolution and seed are not yet stored in projects or exposed in the UI.
- The existing audio synthesizer remains shared across patterns so tails and pending ratchets are not reset by a pattern switch. This behavior still needs explicit audio tests.
- The bank adds approximately 4.8 KB of static state (exact target layout depends on compiler ABI); verify the AC79 memory map and pool budget in the firmware build.
- The new host test has been added but has not yet been executed in this environment. No firmware build or hardware test is claimed.

