# Shared LFO architecture decision

Date: 2026-12-17
Repository: `glitch1981-cmyk/fm1-x0x`
Branch: `work`

## Accepted user direction

Use one small, reusable LFO DSP implementation across all three active X0X instruments: FM6, the remaining 303, and TR-909.

"Shared" means shared implementation and common control vocabulary, **not one global phase or modulation signal**. Each instrument owns independent configuration, phase, enable state and destination. Changing the LFO on one instrument must never change another instrument.

## Common control contract

Keep the first version deliberately small:

- Rate: 0..127
- Depth: 0..127
- Waveform: Sine, Triangle, Square
- Destination: instrument-specific adapter (FM6 Pitch, Timbre or Amp; 303/909 destinations are audited against their DSP parameters)
- Enable/disable

The generic DSP utility must not know about instruments, UI, project storage, sequencer or FX. Each instrument has its own settings/state instance using the same simplified implementation; Rate, Depth, Waveform, Destination and Enable are independently configurable per instrument. Instrument adapters map the bipolar LFO value to valid native parameters and clamp it to safe ranges.

Do not add a modulation matrix, key-sync, delay, tempo sync or additional waveforms in this shared layer. The original Felucca FM6 patch LFO is fully replaced by this simplified LFO. Its runtime, timing clock, lookup table and UI controls are removed; legacy bytes remain only to preserve the 155-byte patch ABI and are ignored.

## Per-instrument ownership

- FM6: one independent instance of the simplified shared LFO. The adapter supports Pitch, Timbre (modulator level) and Amp (using each operator's existing AMS sensitivity). The old Felucca LFO generator/clock and patch-level LFO controls are removed. Preserve all non-LFO FM6 patch, operator, algorithm, envelope and voice behavior. Legacy LFO bytes are reserved and ignored.
- 303: independent LFO state for the 303 part. Its destination mapping must be derived from the existing 303 parameter/DSP contract; do not invent a parameter or alter the 303 oscillator/filter behavior when depth is zero.
- TR-909: independent LFO state for the 909 part. Destination mapping must be audited against the actual per-voice parameter/DSP contract. Do not broadcast modulation to every drum voice unless the UI explicitly selects that voice or the design audit proves a part-wide target is musically and technically correct.

## UI contract

Use the existing X0X interface and the 303 pages as the interaction/layout reference. Do not introduce a separate editor or a generic new menu system.

- Keep navigation, labels, four encoder parameter cells, and on-screen hints consistent with the 303 workflow.
- Provide a common LFO page/interaction pattern for each instrument.
- The page must clearly identify the selected instrument, destination and current values.
- Provide one simplified LFO page for FM6 using the same control model as 303 and 909. Remove the obsolete native FM6 LFO page/controls; do not present two LFOs.
- Preserve the established short LFO press behavior for MIX; use a discoverable navigation path for the LFO page rather than an undocumented gesture being the only way to reach it.
- Do not change the existing 303 or 909 pages' control meanings.

## DSP and persistence requirements

1. Preserve the generic `x0x_lfo_t` utility and its per-sample phase behavior.
2. Give each instrument independent state; do not share phase or settings.
3. Keep LFO disabled by default and Depth=0 an exact no-op for each instrument.
4. Apply modulation through the instrument's audio-side command/update boundary; UI code must not write DSP state directly.
5. Persist each instrument's own LFO settings with backward-compatible defaults and migration tests.
6. Do not couple LFO state to the FX bus. FX may share UI conventions but not modulation runtime state or audio routing.
7. Remove the original FM6 LFO implementation and obsolete LFO patch controls/fields after auditing all references. Define backward-compatible handling for old project/patch data so non-LFO FM6 settings remain intact and legacy LFO bytes are safely ignored or migrated.
8. Measure RAM, DSP pool and CPU after every integration. The last verified target report had only 512 bytes of static RAM free, so any added state must be justified and measured; no unbounded/static buffers.

## Required tests

- Generic LFO deterministic phase progression, rate bounds, waveform range/periodicity and chunk invariance.
- Independent FM6/303/909 states: changing or advancing one does not affect the others.
- Disabled and Depth=0 are exact no-ops in each instrument's audio path.
- Destination bounds and no mutation of stored source patches/parameters.
- Existing 303 and TR-909 golden-render/reference suites remain unchanged and green.
- FM6 reference comparison remains independent; with the shared LFO disabled or Depth=0, FM6 must match the intended baseline with the legacy LFO contribution neutralized. Document any unavoidable difference from patches that previously relied on the legacy LFO.
- Project save/load and legacy migration for each instrument's settings.
- Target RAM, DSP-pool and CPU measurements with all three LFO instances active.

## Implementation order

1. Audit the 303 and TR-909 DSP parameter contracts and existing regression coverage. Define only real, musically useful destination adapters.
2. Implement the 303 adapter and tests without changing its default sound or behavior.
3. Implement the TR-909 adapter and tests, including explicit voice-selection/target semantics.
4. Extend project persistence with backward-compatible defaults and verify old projects.
5. Present the LFO controls using the 303-style X0X page grammar for all three instruments.
6. Run full host/reference tests, emulator UI tests, firmware build, package and memory reports.
7. Physical FM-1 listening/controls remain a separate acceptance gate; never claim it passed without device testing.

## Explicit non-goals

- No single global LFO signal shared by all instruments.
- No automatic broadcast to all 909 voices.
- No parallel legacy/native FM6 LFO alongside the simplified shared LFO.
- No changes to FX algorithms or routing.
- No 303/909 sound redesign.
- No reduction of FM6 polyphony or sequencer chord capacity.
- No firmware release package until reference, target-build and memory gates pass.

## Current implementation status (2026-12-17)

- Generic reusable LFO primitive exists in `firmware/src/dsp/lfo.h`.
- FM6 is the only connected consumer at present. Its independent state is embedded in the FM6 engine object and controlled through the audio command queue.
- FM6 now exposes one simplified LFO page with Pitch, Timbre and Amp destinations; Amp reuses the operator AMS sensitivity. The legacy Felucca LFO runtime/clock/header/tests and generated 100-entry delta table have been removed. Legacy patch-level LFO bytes remain reserved in the 155-byte patch format. 303 and TR-909 are not yet connected. Host/full-suite tests, emulator checks, AC79 build and package attestation passed; physical FM-1 and upstream FM6 reference comparison remain open.
- 303 and TR-909 are **not yet connected** to the shared LFO.
- The UI has not yet been fully aligned across all instruments to the 303 interaction model.
- Physical FM-1 audition has not been performed for this shared-LFO integration.
- Latest verified AC79 report after FM6 native LFO removal: static RAM 97,792 / 98,304 bytes (unchanged); DSP pool 335,656 / 344,064 bytes (36 bytes lower than the prior 335,692-byte report); firmware image 359,128 bytes (1,620 bytes smaller than the prior 360,748-byte image). Re-measure after every further integration.
