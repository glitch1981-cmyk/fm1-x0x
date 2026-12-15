# Changelog

All project changes are recorded here. Development takes place only on the `work` branch.

## 2026-12-15 — Reuse-first DX7 integration scope

- Clarified that this is not a rewrite of the existing X0X instruments: retain the current TB-303 A and TR-909 engines.
- Remove only the unwanted 808, TB-303 B, and Break components after dependency mapping.
- Felucca is a read-only source for its already-working DX7/FM6 engine and associated sequencer; isolate and adapt those components into X0X instead of implementing a new DX7 engine.
- Keep X0X as the sole development base and reuse its FM-1 controls, interface, shared transport, mixer, FX, MIDI, and platform services.
- No legacy X0X project files need to be preserved or imported. Define a clean project format for DX7 + one TB-303 + TR-909; continue verifying system settings, backup integrity, and platform storage.
- Updated `docs/plans/2026-12-15-dx7-303-909-migration.md` to reflect this reuse-first approach.

## 2026-12-15 — Architecture audit and migration plan

- Completed a first-pass reference map across the audio engine, sequencer, pattern model, project persistence, UI, startup loop, sample editor, build graph, and regression tests.
- Confirmed that UI and persistence depend heavily on positional part IDs; the new part model and project migration must be designed before deleting engines.
- Identified the current overload guard as 303/808-specific; it must be reworked for DX7 rather than carried over unchanged.

- Added `docs/plans/2026-12-15-dx7-303-909-migration.md`.
- Mapped the current coupling across the build, DSP/audio engine, sequencer/pattern model, project persistence, UI, tests/assets, and platform/update foundation.
- Recorded the required cleanup and integration order, including a clean new project format with no legacy X0X project import.
- No firmware, DSP, UI, sequencer, storage, or platform code was changed.
- Full baseline build/test has not yet been run; target toolchain and SDK prerequisites must be confirmed.

## 2026-12-15 — Project baseline and repository rules

- Established `glitch1981-cmyk/fm1-x0x` as the sole firmware project foundation.
- Reserved `main` as an unchanged copy of the upstream X0X baseline.
- Designated `work` as the only development branch.
- Restricted all repository writes and commits to this repository and its `work` branch.
- Other repositories may be consulted as references only; do not modify them.
- Before removing or replacing components, map dependencies and verify the build and tests.
- Record each logical change here and commit it separately.
- Target instrument set: existing X0X TB-303 A and TR-909 plus the existing Felucca DX7/FM6 engine and sequencer, integrated with shared transport, mixer, effects, MIDI, and project storage.

This entry records project policy and scope; no instrument engines or firmware components have been changed.
