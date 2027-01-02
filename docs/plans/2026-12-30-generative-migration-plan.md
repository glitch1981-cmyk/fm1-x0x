# Generative-first migration plan (808)

Date: 2026-12-30
Working branch: `808`
Repository: `glitch1981-cmyk/fm1-x0x`

## Goal

Turn the X0X FM-1 firmware into a generative-first instrument while retaining the existing sound engines, audio path, platform services, and established UI interactions wherever they are not explicitly sequencer-specific.

This document is a migration plan and source-audit record. It does not claim that firmware changes have been implemented, built, or tested.

## Product decisions

- Remove the Native pattern/song sequencer as a product subsystem; do not retain its pattern playback as a secondary mode.
- Keep the existing UI and established interactions. Keep the SEQ interface as voice/instrument selection and context indication; remove Native Sequencer runtime, pattern editing/playback, and step-playhead behavior behind it. Add generator controls as a new page under ARP, not as a replacement for existing ARP functions and not under SEQ.
- Grids A drives the TR-909; Grids B drives the TR-808.
- One shared Marbles engine supplies two independent event streams to Open303 A and Open303 B.
- Remove native sequencer LENGTH/RATE controls. Grids own drum event density/structure; Marbles owns the two bass streams.
- Retain a compact master transport/clock service for BPM, swing, start/stop/reset, tap tempo, and supported internal/external sync.
- Preserve live audition/manual input, sound editing, kits, the mixer/master/FX for the retained instruments, audio rendering, and platform infrastructure unless a dependency audit proves an item is sequencer-specific.
- Remove Breakbeat (BRK) completely, including its DSP/player, voice and mixer channels/sends, UI and live input, command/event paths, project storage, sample/loop assets, second-core jobs, tests, and build references. Do not leave an empty BRK mixer strip or compatibility placeholder.
- Do not assume shared FX is an acceptable replacement for per-instrument individuality without a separate design decision.

## Storage and compatibility policy

- There are no legacy user projects that need to be preserved.
- Do not build a compatibility or migration layer for the old Native Sequencer, pattern/song, TB-3PO, or Motion project data.
- Remove obsolete serialization fields and old-format migration code as part of the dependency-closed source cleanup.
- Keep only the new project representation required by the generative instrument and current sound/settings state. Do not delete unrelated storage, settings, or platform services.
- This policy does not waive dependency checks: every removed field, API, UI action, test, and build reference must be accounted for before the cleanup commit.

## Repository/source baseline

The `808` branch was created from the fork's `main` at:
`71ecee94916d5b3b7f498083303d015361fe338d`.

The branch retains the X0X sound engines and application shell. BRK, TB-3PO, and Motion implementation, UI/runtime hooks, project data, tests, and build references have been removed. Native pattern/song playback and storage remain under active removal.

## Confirmed source coupling to resolve before deletion

- `engine.c` owns `seq_t seq` and advances it from the audio render path. Its sequencer sink dispatches drum triggers, bass note on/off, breakbeat events, MIDI output, and UI step callbacks.
- `engine.c` also uses sequencer state for probability conditions, breakbeat pattern state/mute, motion step callbacks, and FX tempo via the sequencer tempo accessor. These must be separated, removed, or replaced deliberately.
- Manual command-queue paths (`engine_drum`, `engine_bass_on/off`) are separate from sequencer sink dispatch and should be retained as live-input APIs.
- MIDI input contains direct note handling as well as realtime transport/clock handling. Preserve useful note input while migrating realtime clock ownership into the master transport abstraction.
- Motion is a separate module but its playback is pattern/part/step-driven. It cannot simply remain active after native pattern playback is removed. Decide explicitly whether to remove it or redesign it as generator/transport-driven modulation.
- TB-3PO is coupled to native bass pattern structures and step data. It is not the desired Marbles event path; remove it only after UI, project, tests, and all references are closed.
- Breakbeat is coupled across DSP, mixer, live input, command queue, pattern data, project loop slots/storage, UI, tests, and optional second-core scheduling. It is now explicitly out of scope and must be removed completely; close this dependency set before deleting files.
- Project serialization stores pattern/song/motion data in a versioned raw stream. Struct changes require an explicit format migration/compatibility policy; do not alter structs casually.
- Build and tests require external JieLi toolchain/AC79 SDK and several reference repositories. Source inspection alone is not a build result.

## Required architecture before implementation

1. Introduce a master transport/timebase independent of `seq_t`: tempo, swing, start/stop/reset, tap tempo, internal/external clock, MIDI clock ownership and FX tempo sync.
2. Define a bounded, deterministic event interface from Grids A/B and Marbles A/B to the audio engine. Specify timestamp/deadline precision, audio-block alignment, queue overflow behavior, and thread/context ownership.
3. Keep audio render state audio-context-owned; main/UI/generator control updates must cross a safe command/event boundary.
4. Preserve direct live audition/manual note paths independently from generator event scheduling.
5. Specify ARP generator-page navigation and encoder focus using existing UI conventions; leave unrelated pages and interactions unchanged.
6. Decide motion-lane disposition and project-file migration before deleting pattern structures.
7. Complete transitive licensing/provenance review for Grids, Marbles/stmlib, and any imported sample/assets.

## Staged implementation sequence

- Stage 0 — dependency, UI, storage, build, test, and licensing audit (initial audit completed; removal work is ongoing).
- Stage 1 — define transport/timebase and generator event contracts; add host-testable interfaces.
- Stage 2 — integrate Grids A/B behind the new event interface; verify deterministic scheduling and drum output.
- Stage 3 — integrate one Marbles engine with two independent streams to Open303 A/B; verify gate/accent/slide and independent state.
- Stage 4 — add the generator page under ARP without redesigning existing UI interactions.
- Stage 5 — remove TB-3PO and Motion (completed); remove native sequencer, pattern/song editor, and pattern/song storage in dependency-closed increments.
- Stage 6 — add Grids/Marbles generator integration and the ARP generator page while preserving SEQ instrument/voice selection. BRK removal is completed.
- Stage 7 — run host tests, simulator scenarios, target build, memory/pool checks, and hardware validation when the required environment/device is available.

## Guardrails

- All changes and commits are restricted to branch `808`.
- Do not modify `main`, upstream, or create PRs/merges.
- Do not delete code solely because it is adjacent to the sequencer; preserve shared infrastructure.
- No claim of successful build, simulator run, or hardware test without actually running it.
- Each implementation stage must update this plan with changes, commit IDs, and test evidence.

## Expanded dependency audit (2026-12-30)

This is a source inventory, not a claim that removal has been implemented.

### Breakbeat dependency closure

- `engine.c`: global player state, parameter dispatch, pattern-to-player synchronization, live key paths, render/mix gating, status accessors, loop-bank loading, initialization.
- `ui.c`: BRK selector entry, parameter/slot undo records, pattern copy/clear/performance paths, BRK parameter page, BRK step lane and editing.
- `project.c`: legacy BRK pattern fields and project conversion/serialization.
- `seq/pattern.h` and `pattern.c`: BRK part structure, step/slice state, parameter defaults.
- `dsp/breaks.c/h`: complete DSP/player and loop-bank implementation.
- `tools/build.py`: BRK DSP compilation and built-in break-bank generation.
- `tests/run_tests.sh`, BRK host tests/scenarios, break upload/generation tools and web uploader: test/build/tooling dependencies.
- Platform scheduling, mixer sends, storage and generated assets still require closure before deleting the BRK module.

### Native sequencer / TB-3PO / Motion coupling (updated status)

- `engine.c` still owns and advances the native `seq_t` pattern runtime in the render path; routes drum/bass/MIDI/UI callbacks; derives FX BPM from the clock service; and handles MIDI realtime transport.
- `ui.c` still uses pattern/song state for HOME pattern selection, copy/clear, arrangement, undo and performance benchmarking. The SEQ instrument/voice selector is already UI-owned and remains separate from the retired `V_SEQ` page.
- `project.c` still serializes native pattern/song objects. Motion records and old Motion migrations have been removed; remaining pattern/song records are next to be deleted while retaining sound/settings persistence.
- TB-3PO was removed from the pattern/sequencer core, UI/runtime, build scripts, reference suite, and generator assets. The final cleanup commits are `86210f6`, `a57e0a0`, `95e3a21`, `833befb`, `7fc7499`, `d2760dc`, `3254821`, `94cad4b`, `b8995ba`, and `fd37505`.
- Motion dependency closure is removed, including the source module, UI recording/P-lock paths, project storage and host hooks. The obsolete native step controls and LENGTH/RATE pages have also been removed.

### Safe implementation order refined

1. Define and test master transport and generator event interfaces (implemented; clock is still temporarily embedded in `seq_t`).
2. Preserve generator-to-engine event queues and manual/live drum and bass commands (interface implemented; hardware generators not yet integrated).
3. Keep retained instrument/voice selection UI-owned (`ui.part` and `seq_context`); do not duplicate it in `seq_t`.
4. Remove BRK, TB-3PO and Motion dependency closures (completed).
5. Remove remaining native pattern/song runtime and storage while retaining SEQ selector UI and existing sound editing (in progress).
6. Add Grids/Marbles implementations and the ARP generator page against the new contracts.

The original audit above records the initial source inventory; subsequent implementation updates below supersede its initial status. No build or test result is claimed by the audit itself.


## Implementation update (2026-12-31)

### Stage 1 — generator event contract

Added `firmware/src/seq/generator_event.h/.c` and a focused host test.

- One producer in the generator/control context and one consumer in the audio ISR.
- Events carry an absolute 32-bit audio-frame deadline, so scheduling is independent of native pattern steps and has sample-frame precision.
- Event kinds cover drum hit, bass note-on, and bass note-off. The part/voice/note/velocity/flags fields cover the Grids 909/808 and the two Marbles-to-303 streams.
- Queue capacity is 32 entries. The producer must submit events in nondecreasing frame order.
- Full-queue policy is explicit: reject the newest event, retain queued events, and increment a dropped-event counter.
- Release/acquire atomics publish event records safely between the producer and audio consumer. Initialization/reset is only valid while both sides are stopped.
- The interface is connected to the audio engine render loop. Generator events are dispatched at their absolute frame deadlines; rendering is split at the next queued generator deadline.
- The engine producer API validates payload ranges and rejects out-of-order deadlines (wrap-safe, nondecreasing producer contract). Native sequencer, TB-3PO, Motion, and BRK are not yet removed.

Validation:
- The new host test was compiled with `cc -std=c99 -O2 -Wall -Wextra -Werror` and run locally in the available container: PASS.
- GitHub Actions workflow definitions were added for focused clock and event-queue tests, but GitHub did not report workflow runs for these commits; no CI result is claimed.
- Full firmware build and the broader host/scenario suite remain unrun.


### Stage 1 — master clock and audio event integration update

- Master tempo, external MIDI clock measurement, transport requests, and outgoing MIDI clock phase are owned by `master_clock_t`, embedded in `seq_t` for the current transition. Sequencer-facing tempo and transport APIs delegate to this service.
- The engine now owns the bounded generator event queue and consumes it from the audio render loop. It splits render spans at generator event deadlines and dispatches drum hits and Open303 note on/off events.
- The public producer API validates event type and payload bounds. It rejects decreasing deadlines so one out-of-order event cannot block later queued events.
- Project I/O and the host simulator now reference the clock service fields instead of removed `seq_t` fields.
- The host build workflow installs Pillow and builds the complete host simulator. GitHub Actions run `52923585269` for commit `365f1a18a8f8e95f0c75093f5ff9621d331273d5` completed successfully.
- The successful host build confirms the integrated engine compiles in the host environment. It does not confirm target-toolchain lock-free atomics or hardware real-time behavior; those remain open validation items.


### BRK removal — dependency-closure audit

The BRK subsystem is not isolated to the DSP player. Removal must be performed as one compile-safe dependency closure, in this order:

1. **Sequencer and pattern model:** remove the fifth track, BRK mute bit, BRK sink callbacks, fixed 16th-step scheduling branch, `brkpart_t`, loop-slot and per-step slice state. Keep four parts (909, 808, 303 A, 303 B) and their independent timing.
2. **Engine and mixer:** remove `breaks_t`, BRK command and live-key paths, BRK parameter target, BRK MIDI channel/CC role, BRK DSP render and mix/send path, BRK meter/profiling stage, loop-bank APIs and generated bank include. Re-index the four retained mixer parts without changing their sound or controls.
3. **UI:** remove BRK selector/part labels, pages, step/slice keyboard behavior, waveform and slice display, mixer row, mute mapping, song/pattern rows and undo handling. Keep existing SEQ instrument/voice selection behavior for the four retained instruments.
4. **Project format:** remove BRK pattern and sound fields from the new project schema; old project migration is intentionally not required. Keep current 909/808/303 sound settings and master/FX settings.
5. **Assets and build:** remove break-bank generation, import/upload utilities, built-in loop data, BRK host tests and scenarios, and every build/workflow reference. Remove `firmware/src/dsp/breaks.c` and `breaks.h` only after all references are gone.
6. **Verification:** compile and run host tests after each dependency-closed commit; add a repository-wide static reference check so BRK symbols and assets cannot silently return.

The audit confirmed direct dependencies in `pattern.h/c`, `sequencer.h/c`, `engine.h/c`, `project.c`, and `ui.c`, plus build-time break-bank generation in `tools/build.py` and `host/build_host.sh`. The UI contains BRK-specific undo, pattern-copy/clear, live-key, screen, and mixer paths; those must be removed together rather than replaced with an empty part.


### Instrument-selection boundary inspection

- The retained instrument/voice selection is already UI-owned: the selected part is held in `ui.part`, and the SEQ-versus-EDIT navigation context is held in the UI state (`seq_context`). Neither is a field of `seq_t`.
- `seq_t` still owns legacy playback state (`ppat`, `pcue`, chain/song state, mute state and per-track runtime), and the current UI still reads some of that state for pattern cues and transport. Therefore no duplicate instrument-selection structure was added: doing so would create a second source of truth and risk changing the existing SEQ navigation.
- The next safe boundary is the BRK dependency closure. Inspection confirms BRK is still a fifth sequencer track, a pattern payload, a sink callback, and an engine/UI/mixer/project dependency. It cannot be removed by deleting only the DSP files.
- Current branch head at this inspection: `14ac04bc2b2418c701c5ebfcea802c3622a9fe62`. No firmware or host test was run as part of this inspection.


### Implementation update — BRK and TB-3PO removal (2026-12-31)

- BRK dependency closure has been removed from the branch: DSP/player and loop assets, fifth instrument/mixer paths, engine commands and live paths, UI, project data, sample-slot upload tooling, browser-emulator support, build references, and obsolete scenarios.
- TB-3PO dependency closure has been removed: generator implementation and assets, pattern/sequencer configuration, UI controls and workflow, runtime references, reference tests, and stale help actions/comments.
- The latest TB-3PO cleanup commit is `fd37505b9c3a928d15346d61956432265e7cff42`. Its host-build workflow run `52967068514` completed successfully.
- Motion is not yet removed. Its lane data also implements native step p-locks and probability, so removing it requires removing those Native Sequencer features and project serialization together. This is the next dependency-closed task.
- The successful host build validates the host build path only; it is not a target firmware build or hardware validation.


### Native sequencer retirement — UI cleanup update (2026-12-31)

- Removed the retired `V_SEQ` screen enum and its unreachable page/list/screen-reader branches. The physical SEQ button remains mapped to the existing `V_PART` instrument/voice view with `seq_context`; no new selector state was introduced.
- Removed dead Native Sequencer LENGTH/RATE/DIRECTION/TRANSPOSE parameter IDs, descriptors, value accessors, readout labels and display formatting. These controls had already been removed from the visible page set.
- The Native pattern/song runtime and pattern selection on HOME/SONG are not yet removed. `seq_t`, `pattern_t`, project pattern/song objects and their UI workflows remain the next dependency-closure target.
- Commit: `0304a9ef4fe8944a28770fc9b725e0be1d341f85` (`refactor: remove retired native sequencer UI scaffolding`). GitHub Actions host-build run `53008003516` completed successfully.
- Host build validates this cleanup in the host environment only; target firmware build and hardware validation remain outstanding.


### Master Clock application ownership — 2026-12-31

- Application-level transport entry points now address `master_clock` directly: MIDI realtime F8/FA/FB/FC in `engine.c`, UI Start/Stop/Sync and tempo display in `ui.c`, and the OTA shutdown Stop request in `main_fm1.c`.
- FX delay tempo now reads `clock_tempo_steady(&master_clock)` directly. The application no longer calls the legacy sequencer wrappers `seq_start/stop/continue/sync/ext_clock/tempo/tempo_steady`.
- The legacy sequencer still consumes the Master Clock service internally through its clock pointer while its pattern runtime remains active. This commit does not claim Native Sequencer removal.
- Commit: `f262d134e4a000a820a07f944a30abb51b258099` (`refactor: route app transport through master clock`). GitHub Actions host-build passed: https://github.com/glitch1981-cmyk/fm1-x0x/actions/runs/53038314546.
- Target firmware build and hardware timing remain unverified.


### Master Clock API boundary follow-up (2027-01-01)

- Removed the legacy sequencer wrapper declarations/definitions for Start, Stop, Continue, Sync, external MIDI ticks, and tempo getters. Application/UI/MIDI/FX code already called the master clock service directly.
- Sequencer step timing now reads BPM directly from its injected master-clock service; it no longer exports clock/transport control as a sequencer API.
- This is an API-boundary cleanup only: native pattern playback still consumes master-clock transport requests inside `seq_advance()` and remains scheduled for removal in the next stage.


### Master Clock separation update (2027-01-01)

- External MIDI realtime tick intake is now owned by `engine.c`: the engine drains the clock service tick counter, updates the measured external-clock period, and forwards one tick at a time through `seq_external_tick()`.
- `sequencer.c` no longer reads or drains the Master Clock pending-tick queue. Its external-tick handler receives the measured period as an argument and only schedules the instrument tracks.
- Corrected the Master Clock host test to restore the expected 125 BPM before asserting the Q8 MIDI-clock interval; the prior failure was caused by stale test tempo (98 BPM), not by the interval calculation.
- The external-tick extraction and function-boundary fix are in commits `a27522e` and `7b23629`; host build passed on `7b23629`. Test tempo correction is in `6ae15de`; Master Clock test passed there.
- A temporary attempt to add the legacy `seq_test.c` directly to CI exposed that this old test source still references removed BRK/TB-3PO and pre-clock-migration fields. The attempted workflow step was reverted; the existing host-build workflow remains green. A current sequencer regression suite must be rebuilt against the new project model before it can be used as a CI gate.
- Current integration still leaves the sequencer dependent on Master Clock tempo and transport APIs; full service isolation and Native pattern/song removal remain outstanding.


### Native pattern/song retirement — current branch audit (2027-01-01)

The current `808` branch is at `93435904fb8d34a715aa2882e96ca680f25223c1`. The latest Engine host-build workflow for that commit passed:
https://github.com/glitch1981-cmyk/fm1-x0x/actions/runs/53143834793

The following retired subsystems are absent from the source tree: BRK DSP/player, TB-3PO generator, and Motion implementation. The remaining Native Sequencer dependency closure is still present and must not be described as removed:

- `firmware/src/seq/pattern.h/.c`: 32-pattern model for 909/808/303 A/B, including step data and per-pattern swing.
- `firmware/src/seq/sequencer.h/.c`: `seq_t` playback state, per-track scheduling, pattern cues/chains, song playback/recording, mute state, MIDI note echo, and UI playhead callbacks.
- `firmware/src/app/x0x.h`: `project_t.pat[NPAT]` and `arrange_t.song`.
- `firmware/src/app/project.c`: packed project stream currently serializes pattern banks and song arrangement alongside settings/sound.
- `firmware/src/app/engine.c/.h`: sequencer runtime still drives native pattern events and exposes legacy playhead/channel state used by UI/MIDI.
- `firmware/src/app/ui.c`: HOME pattern bank and SONG view/editing, pattern cues/chains, native play/record behavior, and pattern-dependent status/readouts remain.

Removal order:
1. Remove SONG view, song editing/recording/repeat state and song serialization, while keeping the HOME/SEQ instrument selection interactions that are explicitly retained.
2. Remove HOME pattern-bank selection, pattern cue/chain UI and pattern editing; retain per-instrument voice selection and sound pages.
3. Remove native pattern playback from engine and sequencer, then delete `pattern_t`, `song_t`, `sequencer.c/.h`, and obsolete host scenarios/tests.
4. Replace the removed runtime with ARP generator controls and Grids/Marbles event producers. Preserve the Master Clock and the existing audio/sound/mixer/FX path.
5. Run host build and focused tests; separately record that target firmware build and hardware timing still require validation.

No pattern/song removal is claimed by this audit update. The current successful CI run validates only the host build at the branch head.


### Native SONG retirement — implemented (2027-01-01)

The SONG subsystem has now been removed from the active product path:

- Removed the SONG view, bar editor, repeat/length controls, insert/delete/clear actions, song status display, and song-specific key/LED behavior from `firmware/src/app/ui.c`.
- Removed `song_t`, `song_bar_t`, song playback/recording state, and the song branch in the 909 bar-boundary scheduler from `sequencer.h/.c`. Pattern cues and optional pattern chaining remain temporarily until the native pattern runtime is retired.
- Removed the arrangement member from `project_t`; project stream format is now version 3 and serializes only the pattern bank. No old native-song compatibility is retained.
- Removed the dedicated song flash mapping; its numeric object slot is reserved as `OBJ_UNUSED_5` to keep the remaining storage object indices stable.
- Updated firmware and host simulator initialization to use the pattern-only engine signature, and removed song-specific host simulator expectations and backup payload entries.

Commits: `394a11d`, `edc87fe`, `1e70d31`, `27d71ec`, `c6bd0c2`, `a291620`, `32cc3da`.

Validation: Host Build passed at `a291620` (GitHub Actions run 53147177626) and again at `32cc3da` (run 53147442957). This is host validation only; target firmware build and hardware validation remain outstanding.

Remaining native-pattern dependencies: pattern bank `pattern_t`, per-step editing and recording, PRESET cues/chains, native playback in `seq_advance()`, pattern project storage, and host scenarios. These are the next removal target before Grids/Marbles replace the runtime.


### Native pattern note recording retired — implemented (2027-01-01)

- Removed the engine-to-UI MIDI note recording ring buffer and its packed pattern/step metadata.
- MIDI drum note-on and Open303 note-on/off still trigger live instruments; the 303 MIDI-held-note tracking remains for legato/slide behavior.
- Removed UI-side MIDI note draining into drum hit masks and 303 step lanes.
- Removed live keyboard 303 step recording, held-note tie recording, and the old drum white-key step editor helper.
- Drum black-key selection and live audition remain; stopped 303 keyboard audition and octave controls remain.
- REC/Motion knob capture is not yet retired in this change; Motion and its remaining UI/storage dependencies are still scheduled for the dedicated cleanup stage.

Commits: `86a32aa`, `f1b0dc0`.

Validation: Host Build passed on `f1b0dc0` (GitHub Actions run 53153222036). Target firmware and hardware validation remain outstanding.


### Motion retirement audit — residual cleanup completed (2027-01-01)

The Motion implementation, headers, project fields, tests, and build references were already absent from the current branch tree. This pass removed the remaining storage-sector mapping for `OBJ_MOTION` and stale UI copy/actions that still described motion capture or motion transfer. The REC hardware control remains temporarily as the 303 live-keyboard enable; it no longer records notes or knob motion. Its final UI treatment will be revisited with the generator-page interaction pass.

Commits: `4441e34` (flash mapping), `afdf47c` (UI remnants). Host Build passed on `afdf47c` (GitHub Actions run 53153660238).


### Native pattern UI retirement — implemented (2027-01-01)

- HOME is now an instrument overview for 909, 808, 303A and 303B; black keys retain part mute.
- Removed the pattern bank from HOME, white-key pattern selection, pattern copy/paste, chain selection, pattern clear actions, and PRESETS encoder pattern cues.
- Removed the native drum/303 step-grid renderers, step paging, white-key step LEDs, step-specific screen-reader output, and held-step UI state.
- SEQ remains the instrument/voice selector; EDIT retains sound parameter pages. ARP remains the designated generative page entry point.
- The legacy pattern runtime, pattern data model, project storage and internal performance-test scenarios are still present at this stage. They must be removed after the generator replacement path is ready; this change does not claim that Native Sequencer runtime has been fully deleted.

Commits: `54338dd`, `9605f9c`, `3391eb4`.

Validation: Host Build passed on `3391eb4` (GitHub Actions run 53155983273).


### Native pattern cue/chain retirement — implemented (2027-01-01)

- Removed queued per-part pattern cues and whole-pattern chain state from `seq_t`.
- Removed cue application at stopped transport, at the 909 bar boundary, and during tap-sync.
- Removed the pattern-change restart path for other tracks.
- The internal PERF benchmark now selects its three private test patterns by swapping the benchmark pattern pointer between stopped runs; it no longer relies on user pattern cues or chains.
- Removed obsolete host sequencer tests for pattern cues, chain playback, song playback/recording, and external-clock pattern-switch alignment.
- Removed the obsolete `tests/scenarios/patterns.x0x` interaction scenario and its host assertion for a pending cue.
- Pattern-backed runtime and project pattern storage are not yet removed. This is the next dependency-closure stage; the generator event interface remains in place.

Commits: `d856550`, `50d4c70`, `794fdb5`.

Validation: Host Build passed on `794fdb5` (GitHub Actions run 53166975317).


### Native step-navigation API cleanup — 2027-01-01

- Removed the unused `seq_next_step()` declaration and implementation. The old step editor and its navigation consumers had already been removed.
- Host Build passed on `63802f5` (GitHub Actions run 53167197011).
- Remaining work is still the core native pattern scheduler/data model and its project serialization; neither is considered removed yet.


### Single-pattern runtime transition — 2027-01-02

- Removed per-track pattern selection state from `seq_t`. Pattern cues and chains had already been retired; each legacy track now addresses the one active pattern slot directly.
- Removed stale pattern-number announcements and labels from ARP; the ARP page is now classified as generative rather than as a pattern page.
- Host harness no longer exposes obsolete per-part pattern-selection queries.
- The project still stores the legacy pattern payload and the step sequencer still consumes it. This is an intermediate dependency-reduction step, not completion of Native Sequencer removal.


### Pattern bank contraction — 2027-01-02

- Reduced the legacy pattern bank from 32 slots to one active transitional slot. Per-track pattern selection was already removed, so the other 31 slots were unreachable.
- The project stream now serializes only that single slot; current sound/settings storage is unchanged.
- No compatibility migration is provided for old multi-pattern project payloads, consistent with the agreed clean-break policy.
- This is still transitional step-sequence data. It is not the final Grids/Marbles state model and must be replaced when the generator runtime is integrated.


### Generator source and license audit — 2027-01-02

Official upstream references reviewed before implementation:

- Grids algorithm and operating model: https://pichenettes.github.io/mutable-instruments-documentation/modules/grids/manual/
- Grids source and GPL license notice: https://pichenettes.github.io/mutable-instruments-documentation/modules/grids/open_source/
- Upstream Grids implementation: https://github.com/pichenettes/eurorack/tree/master/grids
- Marbles t-generator model: https://pichenettes.github.io/mutable-instruments-documentation/modules/marbles/manual/
- Marbles source and MIT license notice: https://pichenettes.github.io/mutable-instruments-documentation/modules/marbles/open_source/
- Upstream Marbles implementation: https://github.com/pichenettes/eurorack/tree/master/marbles/random

Integration scope:

- Grids is a learned 3-channel drum-map generator with X/Y interpolation and per-channel density. Instantiate two independent cores: Grids A targets the 909 and Grids B targets the 808. Initial mapping proposal: the 3 output channels map to kick, snare and closed-hat voices of the selected kit; other voices remain manually playable. Confirm this voice mapping before wiring events into the engine.
- Marbles integration is limited to the t/rhythm generator functionality needed by this instrument: one shared clock/random rhythm core feeding two independent 303 event streams. CV/X/Y output hardware features are out of scope.
- Preserve upstream copyright and license notices for any adapted source. Grids-derived code remains GPL-3.0-or-later; Marbles-derived code retains its MIT notice. Keep the two provenance notices distinct.
- Do not copy the Eurorack hardware drivers, EEPROM settings, ADC/DAC code, or module UI. Port only the deterministic/random generation logic required by the FM-1 engine.
- Both generators must publish absolute-frame events through the existing bounded generator-event queue. They must not call the DSP engines directly or create a second audio-timebase.
- This audit records the intended integration boundary; it does not claim either generator has been ported or connected yet.


### Grids drum-map core — 2027-01-02

- Added a standalone C implementation of the Grids 5x5 learned drum-map interpolation and three density channels.
- Included the 25 upstream 96-byte map nodes and original 5x5 node topology, retaining Emilie Gillet's copyright and GPL-3.0-or-later provenance.
- Each instance has independent X/Y, randomness, density, PRNG and 32-step position. Two instances can be allocated for the 909 and 808 without shared runtime state.
- Added host coverage for deterministic seeded output, channel mask bounds, density-zero suppression, 32-step wrap and independent initialization.
- This commit does not yet schedule generator events or dispatch drum hits; channel-to-voice mapping and ARP controls remain later integration work.


### ARP Grids channel-to-voice assignment — confirmed 2027-01-02

- Each of the two independent Grids instances (909 and 808) exposes three rhythm channels.
- Each channel has an independently selectable destination voice from the voice set of its own drum machine. Do not hard-wire channels to kick/snare/closed-hat.
- Example assignment for the 808: channel 1 → TOM, channel 2 → SNARE, channel 3 → CLOSED HAT. The 909 assignments are configured independently.
- The ARP Grids interface has exactly three pages per machine:
  1. **X / Y / RND** — map horizontal position, map vertical position and randomness.
  2. **DENSITY** — three independent density controls, one for each Grids rhythm channel.
  3. **VOICE** — three independent voice selectors, one destination instrument per rhythm channel.
- Each voice selector chooses from the voice set of its own drum machine. Do not hard-wire channels to kick/snare/closed-hat.
- Example assignment for the 808: channel 1 → TOM, channel 2 → SNARE, channel 3 → CLOSED HAT. The 909 assignments are configured independently.
- A channel trigger dispatches a drum-hit event for its assigned voice through the shared generator event queue. Preserve existing manual voice selection and audition interactions outside the generator page.
- Keep the three pages and their parameter grouping distinct; do not combine voice assignment with density or X/Y/RND. This entry records the confirmed interface requirement, not completed UI work.


### Grids engine scheduling — 2027-01-02

- Added two independent Grids runtime instances to the engine, one for 909 and one for 808.
- Added main-loop producer scheduling at 16th-note intervals derived from the master tempo and a short audio-frame look-ahead.
- Each of the three Grids channels has an independent destination voice ID; events are submitted to the existing bounded generator event queue and dispatched by the audio render path.
- Added a control API for X, Y, RND, three density values and three voice assignments per machine. The ARP UI pages and project persistence are not wired yet; defaults currently use voice IDs 0, 1 and 2 for each machine.


### Grids ARP controls — 2027-01-02

- Implemented the three agreed ARP pages for both drum machines: X/Y/RND, DENSITY (three channels), and VOICE (three independently assignable voices).
- Encoder changes now read/write the live Grids engine parameters; voice values display the selected instrument name from the relevant 909 or 808 voice list.
- The existing ARP view remains available for 303 parts as a Marbles placeholder; this commit does not yet implement Marbles.
- Project persistence for Grids settings remains a separate follow-up; the current control state is runtime-only.


### Grids settings persistence — 2027-01-02

- Persisted both Grids machines' X, Y, RND, three density values and three voice assignments in the project settings payload.
- Defaults are X/Y 128, RND 0, densities 128 and channel voices 0/1/2 per machine.
- Existing shorter settings payloads retain these defaults because the settings loader copies only the bytes present and leaves appended fields at their initialized values.
- UI changes now mark the project dirty and update both the persisted settings and the live generator. Project load applies the saved values after engine initialization.

- Follow-up: the three ARP pages (X/Y/RND, DENSITY 1–3, VOICE 1–3) are now wired to the live Grids control API. Both machines' nine values are persisted in project settings and restored on load; changes mark the project dirty. Host build passed for this integration.
