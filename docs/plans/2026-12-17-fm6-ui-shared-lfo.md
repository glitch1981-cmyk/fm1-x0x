# FM6 X0X UI and shared-LFO implementation plan

Date: 2026-12-17
Repository: `glitch1981-cmyk/fm1-x0x`
Branch: `work`
Base: `0ccd90e2150c2645a8e5ac0e3ab873099bdf264d`

## User-approved scope

1. FM6 sound engine remains FM6; preserve original patch behavior, all supported algorithms/operators/parameters and six-voice polyphony. Do not claim sonic parity until compared against the pinned Felucca source.
2. FM6 uses the existing X0X sequencer transport/pattern workflow and the 303 screen/interaction grammar as its UI reference. FM6 keeps six simultaneous notes per step and its own length/rate/direction/transpose semantics. Do not copy 303 NOTE/TIE/REST, accent or slide semantics.
3. FM6's visible controls and pages should feel native to X0X: same navigation grammar, labels, four encoder cells, prompts and screen hierarchy as the 303. Operator/algorithm/feedback/patch controls remain FM6-native.
4. One reusable simplified LFO implementation serves FM6, the remaining 303 and TR-909. Each instrument has its own independently configurable settings/state (Rate, Depth, Waveform, Destination, Enable). The implementation is common; settings and modulation state are per instrument, not one global signal.
5. Fully replace and remove the original FM6 patch LFO. The simplified shared LFO is FM6’s only LFO; do not preserve the old one as an additional layer. Audit and remove its code paths, UI controls and obsolete patch fields safely, while preserving all non-LFO FM6 synthesis features and patch data.
6. Do not change the 303 or TR-909 sound when their shared LFO is disabled or at depth zero.
7. Do not remove or reduce existing instrument features. 808, BREAK and the second 303 remain removed.

## Current verified baseline

- Branch head at plan creation: `0ccd90e2150c2645a8e5ac0e3ab873099bdf264d`.
- Existing generic LFO primitive: `firmware/src/dsp/lfo.h`.
- Existing shared-LFO consumer: FM6 only.
- FM6 now has one shared LFO page; the old Felucca LFO runtime, clock and UI page have been removed. The 155-byte patch ABI remains unchanged with legacy LFO bytes reserved.
- Existing FM6 chord-step model stores six notes and shared velocity/gate.
- Recent CI passed FM6 host/emulator tests, persistence scenario and target firmware build on the previous code baseline.
- Latest verified AC79 report after native FM6 LFO removal: static RAM 97,792 / 98,304 bytes (unchanged); DSP pool 335,656 / 344,064 bytes (-36 bytes); firmware image 359,128 bytes (-1,620 bytes). Host `sizeof(fm6_t)` fell from 3,140 to 3,104 bytes.
- Host/full-suite tests, emulator checks, AC79 firmware build and package attestation pass for the FM6 native-LFO replacement. No physical FM-1 test has been performed; upstream FM6 golden-render comparison remains open.

## Work packages

### A. Finish FM6 sequencer interaction using the 303 as the model

- Match the 303's step-entry grammar: tap/hold/select/preview and clear behavior, adapted to six FM6 chord slots.
- Make selected step and selected chord slot authoritative and predictable.
- Test adding, selecting, editing and removing one note without damaging the other five.
- Keep shared per-step velocity and gate semantics explicit.
- Retain keyboard chord recording and live recording at the FM6 playhead.
- Reuse X0X transport, pattern selection, length, rate, direction and transpose where compatible; keep FM6-specific semantics and data layout.
- Render a clear FM6 chord/step roll in the 303 visual language, showing chord occupancy, selected note, velocity/gate, cursor and playhead.

### B. Align FM6 sound UI with the X0X/303 interface

- Audit the current physical FM-1 key/encoder map before changing assignments.
- Use the existing X0X page structure and four right encoders.
- Group FM6 controls into useful shallow pages: algorithm/feedback, operator level/ratio/envelopes, voice/pitch, one simplified shared LFO page (Pitch/Timbre/Amp), patch selection and part mix. Do not retain a separate native/legacy LFO page.
- Show clear labels, values and context hints for every encoder.
- Keep the master-volume control dedicated to master volume.
- Do not invent hardware inputs or hide essential operations behind undocumented button chords.
- Keep SAVE/clear/reset actions distinct and non-destructive to sound settings.

### C. Extend the shared LFO to the 303 and TR-909

- Audit the real 303 and 909 DSP parameter paths before choosing destination mappings.
- Reuse `x0x_lfo_t`; do not fork a separate oscillator implementation per instrument.
- Keep independent state/configuration per instrument.
- Define only supported native destinations. For 909, explicitly decide whether the target is the selected voice or a documented part-wide control; never silently modulate every voice.
- Route UI changes through the existing audio command queue/update boundary.
- Persist per-instrument settings with backward-compatible project defaults.
- Test exact no-op behavior at disabled/Depth=0 and unchanged golden renders.
- Measure target RAM, DSP pool and CPU before proceeding. The 512-byte RAM headroom is a hard constraint.

### D. Verification and acceptance

- Run all host tests and golden/reference suites.
- Run browser emulator UI tests for FM6, 303 and 909 navigation/parameter behavior.
- Run project save/load and legacy migration tests.
- Build the AC79 firmware and inspect RAM/POOL/CPU reports.
- Compare FM6 output against the pinned upstream Felucca implementation using matched patch, note events, velocity, sample rate and render length.
- Do not publish a flash package until the reference and target gates pass.
- Physical FM-1 listening, controls and installation remain a separate user acceptance test.

## Execution order

1. Complete FM6 single-note chord-slot edit/delete tests and fix only proven defects.
2. Audit 303/909 DSP destinations and memory ownership.
3. Implement and test the 303 shared-LFO adapter.
4. Implement and test the TR-909 shared-LFO adapter with explicit voice targeting.
5. Add persistence/migration for 303 and 909 LFO settings.
6. Align the LFO UI pattern and FM6 pages with the 303/X0X interaction grammar.
7. Complete FM6 reference audio comparison and full target/emulator regression.
8. Prepare a flashable package only after all automated gates pass; physical device acceptance is still required.

## Guardrails

- No DSP simplification to make UI work easier.
- Remove the original FM6 patch LFO completely after auditing references and backward-compatible patch/project handling.
- No changes to 303/909 default audio or behavior.
- Common LFO implementation with independent per-instrument settings and state; no single global phase or settings bundle.
- No unmeasured static memory growth.
- No unverified claims of physical-device testing.
- Record every completed change, test and memory result in Git before moving to the next package.
