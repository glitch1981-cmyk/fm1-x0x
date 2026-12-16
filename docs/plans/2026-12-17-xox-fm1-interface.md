# X0X FM-1 interface correction plan

Date: 2026-12-17
Repository: glitch1981-cmyk/fm1-x0x
Branch: work

## Goal

Make the instrument fast and predictable to operate as an X0X groovebox on the physical FM-1 panel. Keep the existing X0X visual language and useful UI v2 infrastructure; do not replace it with a generic Felucca menu system.

The active instrument set is exactly:
- TR-909
- one 303
- FM6

808, Break, and the second 303 remain removed. UI pages, labels, colors, help, key maps, mixer pages, and save/reset actions must not expose or reserve controls for removed parts.

## Findings in current UI

The current `firmware/src/app/ui.c` already contains a substantial UI v2 implementation: part/pattern selection, step entry, per-part parameter pages, four live knob cells, list overlays, confirmation dialogs, pattern/song screens, performance screen, MIDI CC and screen-reader announcements.

The issue is not absence of an interface. It is that its interaction grammar is dense and spread across many combinations:
- ALGORITHM encoder changes part.
- PRESETS encoder cues patterns.
- SELECT encoder changes pages or list rows.
- Four right encoders edit the four displayed parameters.
- SEL opens lists / confirms actions; HOME backs out.
- Buttons also have layered modifier behavior (HOME+REC undo, HOME+PLAY redo, SAVE+REC clear part, SAVE+step paste, etc.).
- White/black keys change roles between HOME, drum, 303, FM6, MIX, and SONG.
This is powerful but requires too much memorization and can make the same physical control mean different things without a clear on-screen prompt.

The existing UI plan `docs/plans/2026-10-03-ui.md` is stale: its part palette and explanatory text still list 808, two 303 parts, and Break. It must be rewritten to describe the actual three-part instrument.

## Physical-panel design constraints

Use the FM-1 controls as the fixed interface:
- Keep the master-volume control as master volume.
- Use the remaining left-side navigation controls only for navigation/selection where the hardware supports it.
- Keep SEL as the explicit confirm/enter action.
- Keep the four right-side encoders as the primary sound-parameter controls.
- Preserve the 12-button panel and octave +/- keys; avoid hidden multi-button chords for essential actions.
- SAVE must never silently overwrite sound/instrument settings. Clear operations need explicit, visible confirmation; reset of sound parameters must remain a separate intentional action.

Do not invent hardware inputs. Verify the exact platform button/encoder mapping in the FM-1 HAL before changing assignments.

## Proposed interaction model

### Main performance screen
- Always show the selected part, pattern, tempo, transport/record state, and unsaved indicator.
- Keep the step grid visible in the main part view.
- Make selected part and pattern immediately accessible.
- The same encoder must not unexpectedly change role between ordinary screens; show its current role in the screen.
- Keep the four right encoders mapped to the four visible parameter cells at all times.

### Part workflows
- 909: white keys = steps; black keys = drum voices; four encoders = current voice parameters.
- 303: white keys = steps when not in keyboard mode; keyboard/record behavior is explicitly indicated; four encoders = synth parameters.
- FM6: white keys = pattern steps in sequencer view; keys used for live notes/chord slots must be explicitly indicated; expose the original engine's useful patch controls in logical pages, not an unstructured wall of operator fields.

### Transport and editing
- PLAY and REC behavior must be visible and consistent.
- Step editing, step audition, accent/tie/slide, and p-lock behavior must have concise on-screen hints.
- Destructive actions (clear part, clear pattern, reset sound) require separate confirmation and must clearly state what will be erased.
- Avoid essential functions that require remembering undocumented modifier combinations.

### Menus and pages
- Remove stale 808/Break/second-303 names and dead page entries.
- Group parameters by musical task: voice/sound, envelope/tone, modulation/effects, part mix.
- Keep global, FX, MIX, SONG and performance tools, but make their entry/exit behavior consistent.
- Prefer shallow pages and contextual labels over deeply nested lists.

## Implementation sequence

1. Audit the real FM-1 HAL button/encoder map and the current X0X input grammar. Produce a physical control map before modifying behavior.
2. Remove stale UI metadata and help text referring to removed instruments; ensure all part counts and labels are exactly three.
3. Simplify the primary workflow and on-screen prompts without changing DSP behavior.
4. Rework FM6 pages around the original Felucca FM6 control model after the engine port is validated.
5. Add host tests for button/encoder dispatch, mode transitions, destructive confirmation, and all three part mappings.
6. Have the user test the UI on the physical FM-1; adjust based on observed navigation friction.

## Acceptance criteria

- Every essential action is discoverable on-screen or via a short help hint.
- No references to removed instruments remain in the active UI or its documentation.
- Four right encoders always have clear parameter labels and values.
- No accidental destructive action; clear/reset confirmations distinguish pattern data from sound settings.
- Part/pattern selection, step entry, transport and recording can be operated without guessing hidden combinations.
- No claim of hardware UI acceptance until the user tests the build on the FM-1.

## Dependencies

Do not use UI work to conceal the FM6 sound defect. Fix and validate the DSP independently. UI layout can be designed in parallel, but FM6 control-page wiring should follow the verified original engine parameter contract.
