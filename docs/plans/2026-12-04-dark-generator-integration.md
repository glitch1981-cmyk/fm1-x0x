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
