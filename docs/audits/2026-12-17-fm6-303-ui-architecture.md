# FM6 303-style sequencer/UI integration audit

Date: 2026-12-17
Repository: `glitch1981-cmyk/fm1-x0x`
Branch: `work`

## Accepted behavior

FM6 uses the same X0X sequencer transport, sample-timed event scheduler, pattern cue/chain/song system and 16-step editing workflow as the remaining 303. It remains a separate six-voice FM instrument. Do not copy the 303's monophonic NOTE/TIE/REST, slide or TB-3PO generator semantics into FM6; preserve FM6 chord polyphony.

## Shared sequencer integration already present

- The common sequencer has a dedicated `TRK_FM6` track and FM6 note-on/note-off event callbacks.
- The FM6 track has independent 64-step pattern data, length, rate, direction and transpose.
- Each step stores up to six simultaneous MIDI notes, one shared velocity and one shared gate.
- `fire_fm6()` releases the preceding chord, emits each distinct note in the new chord, and schedules sample-timed note-off for every chord member. Transport Stop releases all currently sounding FM6 notes.
- FM6 has its own mute bit and is handled by the same pattern cue, chain, song and clock transport as the 909 and 303.

## FM-1 interaction currently implemented

### SEQ view

- PRESETS encoder moves the persistent FM6 edit cursor; it does not change the pattern while FM6 is selected in SEQ view.
- The edit cursor remains independent from the audio playhead.
- OCT +/- selects one of four 16-step banks, preserving the position within the bank and respecting the 64-step storage boundary.
- White keys select/hold a step. A new step press creates a note in the selected chord slot; a held step previews it; a short tap on an existing unedited note removes that slot.
- Black keys select one of the six chord slots.
- REC + keyboard writes notes into the selected step while stopped, or the FM6 playhead step while transport is running. Duplicate pitches reuse their existing slot; the six slots are bounded.

### FM6 PART view

- `SEQUENCE`: LEN, RATE, DIR, TRANSPOSE.
- `CHORD`: NOTE, VELOCITY, GATE for the selected step and chord slot.
- The FM6 patch/operator editor remains separate from sequencer step editing.
- FM6 has its own simplified LFO page; a long LFO-button hold opens it, while a short press preserves the MIX shortcut.

## Existing regression evidence

- `tests/host/seq_test.c` verifies six-note chord dispatch, velocity, gate timing, note-off for every chord note, replacement by the next chord, Stop release, FM6 mute isolation and part mute-bit separation.
- `tests/host/emu_test.mjs` verifies cursor/playhead independence, bank navigation, CHORD-page note/velocity/gate editing, live and stopped chord recording, duplicate-note reuse and filling all six slots.
- The host/emulator workflow on commit `b13f3d2ee26d6f6dc99e0a2b8718ceddb8f6b976` passed (run `50144239169`).
- This is automated host/emulator evidence, not a physical FM-1 usability test.

## Remaining FM6 sequencer checks

1. Add a direct emulator regression for selecting and removing an arbitrary existing chord slot without disturbing the other five notes.
2. Add a pattern save/load round-trip that checks all six note slots plus velocity, gate, length, rate, direction and transpose.
3. Recheck preview note-off when the selected slot/step changes during a held preview.
4. Perform the actual FM-1 control test; user acceptance is still required.

## Guardrails

- Keep the remaining 303's sound engine, generator and step semantics unchanged.
- Keep FM6's six-note chord model and separate patch/editor data.
- Do not add FM6 slide/tie flags by borrowing the 303 pattern format.
- Do not change serialized pattern layout without an explicit format/migration review.
- Do not claim the physical controls or sound are accepted until tested on the actual FM-1.

See `docs/plans/2026-12-17-felucca-fm6-sequencer-rebase.md` for the full sequencer comparison and chronological implementation log.
