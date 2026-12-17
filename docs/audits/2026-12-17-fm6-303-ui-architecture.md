# FM6 303-style sequencer/UI architecture audit

Date: 2026-12-17
Branch: `work`

## Decision

FM6 will use the existing 303 step-entry and sequencer interaction model as its UI template, while remaining a separate FM6 instrument. The 303 DSP, TB-3PO generator, and 303-specific NOTE/TIE/REST, accent and slide semantics must not be applied to FM6. The 303 part remains unchanged and continues to serve as the reference implementation. TR-909 remains unchanged.

## Source state inspected

- `firmware/src/app/ui.c` at blob `e30295664a55c15a9d63c03d159c2652593733ae`.
- `firmware/src/seq/pattern.h`, `pattern.c`, `sequencer.h`, `sequencer.c`.
- FM6 DSP interface: `firmware/src/dsp/fm6.h`.
- Existing sequencer-comparison audit: `docs/audits/2026-12-17-sequencer-comparison.md`.

## Existing 303 workflow worth reusing

- A white key addresses a step in the selected 16-step bank.
- Pressing an empty step creates it immediately; holding the step makes it the active edit target and previews its sound.
- A short tap on an existing step removes it; releasing a held/edited step preserves it.
- While a step is held, the four value knobs edit that step's fields; the 303 implementation supports pitch, gate/tie length, accent, slide and per-step locks/chance through its existing editing path.
- Pressing a later step while holding the first can extend the note with TIE steps.
- REC/live keyboard entry is distinct from stopped step editing. While playing, held notes are written against the sequencer playhead and ties are maintained as the key remains held.
- The 303 roll shows pitch, note activity, accent, slide, playhead and held-step feedback.
- The 303 line retains its own generator settings and seed; these are not FM6 features and must not leak into FM6.

## Existing FM6 data and engine boundary

- Pattern data already stores 64 FM6 steps, each with six note slots, one shared velocity and one shared gate.
- Empty chord slots are `0xFF`; default velocity is 100 and gate is 192.
- FM6 has its own length, rate, direction and transpose.
- The sequencer dispatches FM6 note-on/note-off events separately from the 303 bass callbacks.
- The FM6 UI currently has separate chord-step handling: tapping an empty slot creates MIDI note 60; a tap on an occupied slot removes it; the six note slots are selected independently; keyboard REC writes notes into chord slots.
- FM6 patch editing is already separate from step editing and must remain so. Patch/operator parameters remain FM6-only.

## Proposed FM6 interaction mapping

| 303 interaction concept | FM6 behavior |
|---|---|
| Hold a white-key step | Select and hold the FM6 step for editing/preview |
| Empty step press | Create a note in the selected chord slot (or the first empty slot) |
| Existing step tap | Remove the selected note slot; if no notes remain, the step is empty |
| Pitch knob | Transpose the selected chord note in semitones |
| Accent control | Set step velocity (0..127); no 303 accent flag |
| Gate control | Set FM6 step gate (1..255) |
| Slide control | Not mapped to 303 slide; reserve for an FM6-specific function only after its engine/API semantics are defined |
| Later-step hold gesture | Do not create 303 TIEs; FM6 gate remains a per-step duration |
| REC keyboard | Write held keyboard notes into FM6 chord slots at the FM6 playhead, with duplicate-note and slot-overflow rules tested |
| 303 generator page | Not shown for FM6 |
| 303 note roll | FM6 chord/step roll showing chord occupancy, selected note, velocity/gate, edit cursor and playhead |

The exact four-knob mapping should be finalized against the current 303 knob strip and FM6 macro/API capabilities before code changes. No knob may silently modify the 303 patch or synthesize a fake FM6 feature.

## Important correctness risks to resolve before implementation

1. The current FM6 step press creates a note only in `ui.fm6_slot`; if that slot is occupied while other slots are empty, the press behavior can overwrite or fail to choose the intended empty slot. Define and test slot selection explicitly.
2. FM6 step velocity and gate are shared by all six notes. Editing one chord note must not imply independent per-note velocity/gate.
3. FM6 key preview currently depends on stopped/key-sound state; preview note-off must always release the exact note started, including when the selected slot or step changes.
4. Live REC writes one note at a time, advances the selected slot, and wraps after six. Test repeated notes, full chords, duplicate notes, note-off ordering, and a step boundary while a key is held.
5. Existing shared cursor and `fm6_step` selection can diverge if any edit path changes one but not the other. Establish one authoritative selected step for FM6, while preserving the independent sequencer playhead.
6. Do not copy 303 slide/tie/accent flags into FM6 pattern data. Do not route FM6 through `engine_bass_on/off` or TB-3PO.
7. Do not change serialized pattern layout casually; project format and flash compatibility need explicit migration review if the data model changes.

## Implementation sequence

1. Keep this audit as the design contract.
2. Add host tests for FM6 slot selection, step creation/removal, cursor/selected-step synchronization, preview note release, velocity/gate edits, and REC chord capture.
3. Refactor FM6 step editing to use the 303 hold/tap/preview interaction without altering 303 functions.
4. Align FM6 step rendering with the 303 roll's visual language, but display chord occupancy and FM6-native values rather than pitch slides/accent flags.
5. Expose the four step-edit controls using only real FM6 step fields or explicitly implemented FM6 features.
6. Run host tests, target build, project persistence tests and compare FM6 DSP output independently. Do not publish a firmware package until all pass.
7. Leave physical FM-1 confirmation to the user; report it separately from automated tests.

## Non-goals

- No 303 synthesis in the FM6 path.
- No TB-3PO generator on FM6.
- No 303 TIE/slide behavior copied to FM6.
- No change to TR-909 or the working 303 instrument.
- No new independent sequencer UI design replacing the 303 workflow.
