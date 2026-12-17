# 303 / TR-909 preservation audit

Date: 2026-12-17
Repository: `glitch1981-cmyk/fm1-x0x`
Branch: `work`
Reference checkpoint: `a0ee2d8be4d016ac7c91302bcd9203e2c75085ca`
Code reviewed through: `87e0f4319b11022348f10a62e16fc25cc1347d20`

## Decision

TR-909 and 303 must retain their original firmware interaction and display behavior. The persistent edit cursor and the new cursor-centric editing workflow are FM6-only. Do not change either instrument's DSP, parameter pages, step editing, recording, display, LEDs, or pattern semantics.

FM6 keeps its own cursor, chord-step editing, and the FM6-specific display improvements. Shared transport, timing, mixer/output, and project storage remain shared.

## Findings

The checkpoint `a0ee2d8` is before the later dedicated 303 STEP page and the later beyond-loop display changes, but it is not a fully untouched 303/909 baseline.

- `caad47e9` introduced a shared persistent cursor. It made 909 and 303 step presses move the cursor, added cursor frames to both displays, and routed the SELECT encoder to cursor movement.
- `244c820c` changed step-bank navigation to clamp to the current pattern length.
- `bedd4dc` changed navigation to expose all 64 stored steps, including steps beyond the loop length.
- `773fdb8` moved cursor navigation from SELECT to PRESETS, changing PRESETS behavior in the sequencer for all parts.
- `a702522` added the 303-only STEP page and cursor-based NOTE/GATE/ACCENT/SLIDE editing.
- `8391e46` changed the 303 roll to display prewritten steps beyond loop length.
- `f38502d` changed 909 grid rendering beyond loop length and shared header text; it also changed FM6 rendering, which must be retained only for FM6.
- Later FM6 emulator/test commits contain useful FM6 work and must not be wholesale reverted.

## Required scoped restoration

1. Restrict persistent cursor state, movement, PRESETS cursor navigation, cursor synchronization, and cursor rendering to FM6.
2. Restore PRESETS pattern-cue behavior when 303 or TR-909 is selected.
3. Restore the original 303 step-page set and held-step editing workflow; remove the added 303 STEP page and its cursor-only editing path.
4. Restore original 303 roll behavior for steps beyond active loop length.
5. Restore original 909 grid behavior for steps beyond active loop length.
6. Keep FM6 cursor/chord editing and FM6-specific beyond-loop rendering.
7. Keep shared transport, scheduler, mixer/output, project persistence, and the removal of 808 / Break / second 303 unchanged.

## Validation required before closing this audit

- Host/emulator regressions confirm 303 and 909 PRESETS, step keys, bank navigation, displays, recording, and held-step editing match their pre-cursor behavior.
- FM6 cursor movement, all four 16-step banks, chord-slot editing, and playhead/cursor separation still pass.
- Run host tests, emulator tests, and the target firmware build.
- No physical FM-1 test is claimed until the user tests the device.
- Do not offer a flashable candidate until the separate FM6 golden-render, macro-control, audio-path, and memory/CPU gates pass.

## Implementation update

Scoped restoration was committed in `d3255e5e5ab7d54fbbb43661a5c15db95d944545`:

- Removed the 303 STEP page and its cursor-only encoder editor.
- PRESETS cursor movement and cursor synchronization now run only for FM6; 303/909 PRESETS again cues patterns.
- Removed 303/909 step-key cursor side effects and both cursor frames.
- Restored the 909 grid's original active-length rendering.
- Restored the 303 roll's original active-length rendering.
- Retained FM6 cursor, chord editor, and FM6-specific beyond-loop rendering.

Regression test changes were committed in `11a42f166e0ab4ec64c24cc609fe4d4c52486084`. They assert that PRESETS and bank navigation on 909/303 do not move the FM6 cursor, while FM6 retains cursor movement, bank navigation, and playhead separation.

## Validation update (2026-12-17)

- Commit `41433b8c60325dd001ea482d139a1237290d5800` fixed a stale `active` reference left in the restored 303 roll renderer; the target compile had caught it.
- Commit `508f03e7ea187a752047295292603e3242af1521` corrected the emulator regression test to select parts through the original one-step part encoder.
- GitHub Actions run `49999401730` (`FM6 DSP host tests`) completed **successfully** for `508f03e`: isolated FM6 host tests passed, browser emulator built, and the expanded emulator UI test passed.
- Firmware build / full reference test workflow `49999089194` for `41433b8` remains in progress at the pinned AC79 SDK checkout step. It has not yet reached firmware compilation or the full `tests/run_tests.sh` reference suite.
- The subsequent full-build run for `508f03e` is queued behind that workflow.

## Status

Scoped 303/909 restoration is committed. FM6 host DSP tests and emulator UI regressions pass. The device-target firmware build and full 303/909 golden/reference suite are **not yet validated**. No physical FM-1 test or flashable candidate is claimed.
