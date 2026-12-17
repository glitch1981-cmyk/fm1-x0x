# Felucca / X0X sequencer comparison

Date: 2026-12-17

## Reference
- Upstream: `hugelton/Felucca`
- Pinned source: `f5b8b5d84fa322ec662f8918d78701a7366345d`
- Relevant upstream files: `firmware/src/seq.c`, `firmware/src/ui_input.c`, `firmware/src/ui.c`, `firmware/src/ui_draw.c`, `tests/seq155_test.c`.
- X0X files: `firmware/src/seq/sequencer.c`, `firmware/src/seq/sequencer.h`, `firmware/src/seq/pattern.c`, `firmware/src/app/ui.c`, `tests/host/seq_test.c`.

## What is already present in X0X's sequencer engine
The event scheduler already has a substantial feature set and should be retained rather than replaced wholesale:
- 64-step patterns and independent 909, 303 and FM6 part clocks.
- Per-part length/rate and direction for melodic parts; shared pattern swing.
- Internal and external MIDI clock, MIDI clock/transport output, stable sample-timed events.
- Pattern cueing, per-part cueing, pattern chains, song bars, song recording and per-bar mutes/repeats.
- 303 NOTE/TIE/REST, accent, slide and gate semantics.
- FM6 chord steps and gate timing.
- Drum hit/accent rows, mute state, probability/conditions and ratchet-related pattern data where supported by this fork.

The scheduler is not the primary reason the current sequencer feels inconvenient. The larger gap is the interaction model.

## UX differences found
### Felucca reference
- Has a persistent edit cursor (`ui.cursor`) independent of the live sequencer position (`seq_idx`).
- The cursor can move without changing the playhead; the displayed roll follows the cursor.
- The 16-key step grid is paged through 64 steps. Page changes preserve the cursor's within-page position and clamp to the active pattern length.
- On the drum grid, white keys toggle the selected lane at a step; black keys select drum lanes; accent editing is a deliberate alternate action. The LED map distinguishes hits, accents, beats and the live playhead.
- On melodic step entry, the cursor step can be entered from the note keys; step recording and live recording are distinct modes.
- Step detail editing, chance, ratchets, locks and nudges are explicit operations, not tied to moving the playhead.

### Current X0X UI before this change
- `SELECT` encoder navigated parameter pages, not an independent step cursor.
- Drum and 303 editing relied heavily on tapping/holding a physical step key. The 303's four direct step controls were only active while a step key was held.
- FM6 kept a separate `fm6_step` selection while drum/303 had no unified persistent selection.
- The playhead was drawn, but there was no common persistent edit cursor across the three parts.
- OCT +/- switched 16-step banks, but page bounds were not constrained to the pattern's active length.

## First implementation slice
Commits:
- `caad47e9b050975bb4b1ee3d237586777bba5038`: add persistent cursor and selection rendering.
- `244c820c2b7433f609eb779066b058d13c0a2cbe`: clamp step-bank navigation to the active pattern length.

Changes:
- Added one absolute 0..63 edit cursor shared by the selected 909, 303 or FM6 part.
- In SEQ view, the SELECT encoder now moves the edit cursor; the existing SEQ button still cycles the parameter pages, and SELECT still navigates lists when a list is open.
- Cursor movement automatically follows the relevant 16-step bank and is clamped to the physical 0..63 range. All four banks remain editable even when the loop length is shorter, so users can enter steps before extending LEN.
- OCT +/- bank changes preserve the cursor's position within the 16-step page and clamp only at the four physical banks, not at the current loop length.
- Editing a step with a white key places the persistent cursor on that step.
- Added a visible cursor frame/highlight to the drum grid and 303 roll; FM6's selected step follows the same cursor.
- The sequencer playhead remains separate and continues to be rendered from the audio scheduler.

## Constraints / non-goals
- Retain exactly three musical parts: TR-909, one 303 and FM6.
- Do not reintroduce 808, Break or a second 303.
- Do not alter the DSP engines to implement sequencer navigation.
- Do not copy Felucca's four-synth-track assumptions or its key/button map literally; adapt the interaction to FM-1.
- Do not release a flashable package from this first cursor change. Host/target builds and interaction tests must pass first; physical FM-1 verification remains with the user.

## Remaining work
1. Add a proper UI/emulator regression test for cursor movement, cursor/playhead separation, bank changes and the 64-step storage boundary.
2. Make step editing cursor-centric so the user does not need to hold a step key merely to edit its fields.
3. Rework the 909 grid workflow: selected lane, hit/accent editing, cursor and playhead feedback.
4. Rework 303 entry to match Felucca's distinct step-entry/live-recording modes while retaining this fork's 303 sound engine and TB-3PO data.
5. Make FM6 step/chord entry use the same cursor model and reduce hidden gestures.
6. Audit pattern/song workflow, undo/clear safety and project persistence; add tests for each behavior.
7. Validate the complete interaction on the real FM-1 after a tested package is available.

## Validation results (2026-12-17)

- FM6/sequencer host workflow: success.
- Dedicated FM-1 browser emulator UI regression: success. The test verified cursor movement, access to all four 16-step banks at LEN 16, clamping at step 64, returning to bank 1, and playhead movement without cursor movement.
- Emulator audio reference: 168,021 samples, peak 0.261, max difference 3.05e-5; screen and LEDs rendered.
- Target firmware build and full repository tests: success on code commit `d064bc51c77776fa766a60c3bd7cbccc9847f060`.
- Firmware package: 609,682 bytes, identity `FM-1_900`; SHA-256 `9f1bd3818a3dc36e0a4a1a8daa2cd03622a9dfc4aaceae46074302b179274390`.
- Memory: image 357,340 B; RAM .data + .bss 96,952 / 98,304 B; pool 335,856 / 344,064 B.
- No physical FM-1 test has been performed. The package is not being offered as an install candidate while FM6 golden-reference comparison and the remaining cursor-centric step-edit workflow are outstanding.

## Second interaction slice: 303 cursor STEP page

- Added a dedicated `STEP` page to the 303 SEQ view, after `SEQUENCE` and `KEYS`.
- PRESETS chooses the cursor step; K1 edits its note, K2 its gate/length/tie, K3 accent, K4 slide. This path works without holding the physical step key.
- The held-step gesture remains available for audition and the existing direct edit behavior.
- Cursor step edits do not trigger a preview note that could remain sounding after the encoder is released.
- The 303 roll now draws prewritten notes beyond the active loop length in a dimmed style, so users can see content before extending LEN.
- The emulator regression verifies the 303 part, cursor selection, STEP page, and all four encoder edits without a held key.
- Target build/full repository tests passed on `7aa0253f55ddad53881d3fe2239409225619fcc6`; package SHA-256 `84b6fb4226c67c1a9e472aab14c54b1c4ddeb70d8c2e950727282bfcb17300ee`. Memory: image 358,728 B; RAM 96,952 / 98,304 B; pool 335,856 / 344,064 B.
- Emulator audio comparison remains at 3.05e-5 maximum difference; screen and LEDs render. This is not physical FM-1 verification.
