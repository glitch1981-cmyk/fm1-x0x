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

The branch contains the X0X application tree, including:
- `firmware/src/app/engine.c`, `engine.h`, `ui.c`, `project.c`;
- `firmware/src/seq/sequencer.c`, `sequencer.h`, `pattern.c`, `pattern.h`;
- `firmware/src/seq/motion.c`, `motion.h`;
- `firmware/src/seq/tb3po.c`, `tb3po.h`.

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

- Stage 0 — dependency, UI, storage, build, test, and licensing audit (source audit in progress; no source cleanup committed yet).
- Stage 1 — define transport/timebase and generator event contracts; add host-testable interfaces.
- Stage 2 — integrate Grids A/B behind the new event interface; verify deterministic scheduling and drum output.
- Stage 3 — integrate one Marbles engine with two independent streams to Open303 A/B; verify gate/accent/slide and independent state.
- Stage 4 — add the generator page under ARP without redesigning existing UI interactions.
- Stage 5 — migrate or remove native sequencer, TB-3PO, pattern/song editor, native LENGTH/RATE, and sequencer-specific UI/storage in dependency-closed increments.
- Stage 6 — remove Motion and Breakbeat completely, including all UI, storage, audio/mixer, command, test, and build references; preserve SEQ only as voice/instrument selection UI.
- Stage 7 — run host tests, simulator scenarios, target build, memory/pool checks, and hardware validation when the required environment/device is available.

## Guardrails

- All changes and commits are restricted to branch `808`.
- Do not modify `main`, upstream, or create PRs/merges.
- Do not delete code solely because it is adjacent to the sequencer; preserve shared infrastructure.
- No claim of successful build, simulator run, or hardware test without actually running it.
- Each implementation stage must update this plan with changes, commit IDs, and test evidence.
