# Changelog

All project changes are recorded here. Development takes place only on the `work` branch.

## 2026-12-15 — Architecture audit and migration plan

- Completed a first-pass reference map across the audio engine, sequencer, pattern model, project persistence, UI, startup loop, sample editor, build graph, and regression tests.
- Confirmed that UI and persistence depend heavily on positional part IDs; the new part model and project migration must be designed before deleting engines.
- Identified the current overload guard as 303/808-specific; it must be reworked for DX7 rather than carried over unchanged.

- Added `docs/plans/2026-12-15-dx7-303-909-migration.md`.
- Mapped the current coupling across the build, DSP/audio engine, sequencer/pattern model, project persistence, UI, tests/assets, and platform/update foundation.
- Recorded the required migration order and the need for explicit project-format migration before changing persisted structures.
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
- Target instrument set: one TB-303, one TR-909, and a DX7-compatible FM engine, with shared transport, sequencing integration, mixer, effects, MIDI, and project storage.

This entry records project policy and scope; no instrument engines or firmware components have been changed.
