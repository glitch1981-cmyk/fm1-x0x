# Ambient Break prototype — design notes

Status: architecture proposal; no DSP replacement implemented yet.

## Goal

Turn the existing BREAK part into a dark, evolving ambient texture generator while preserving the X0X part's external contract and performance behavior. This is a replacement of the sound source/rendering layer, not a redesign of the sequencer or UI.

## Non-negotiable compatibility

- Keep the BREAK part, its place in the mixer, and its existing sequencer step gating.
- Preserve the BB Gen trigger-selection behavior: Complexity, Anchor, Roll, Fill, Phrase, A/B bank decisions, trigger cadence, and retrigger probabilities.
- Preserve the existing 8 live slice keys and their last-note-priority behavior.
- Preserve Reverse, Half Speed, Stutter, transport start/stop, step gate, pinning, and A/B bank switching semantics.
- Preserve parameter indices, ranges, saved-project layout, UI positions, MIDI CC mapping, and Reverb/Delay sends.
- Do not modify 909, 808, 303A, or 303B.
- Do not add a second full effects chain; use the existing mixer sends and FX bus.

## Proposed sound architecture

Replace the ADPCM sample decoder/player as the sound source with a compact procedural texture voice. Keep the generator and its timing layer intact.

Each of the two existing A/B banks becomes a compact texture state (not a large sample bank). Each of the existing two playback voices remains available for click-free crossfades.

A voice is built from:
1. A stable low-frequency tonal foundation.
2. Two low-cost oscillators with a restrained detune/interval relationship.
3. A low-level noise/air component.
4. Slow, bounded modulation (drift plus optional LFO).
5. The existing part filter, level, and FX sends.

The eight existing slice indices become eight repeatable texture articulations/regions. A slice trigger selects a deterministic variation in oscillator phase, tone balance, modulation phase/rate, or noise colour. It must not create an unrelated random patch on every hit.

## Mapping existing controls

The mapping below is a working hypothesis only. Existing control names and numeric ranges remain unchanged. Final mappings must be checked against UI labels, project serialization, and MIDI CC.

- Complexity: amount of texture variation between the eight slice articulations.
- Anchor: strength of the stable tonal identity / tendency to return to the bank's base texture.
- Roll: probability/amount of neighbouring or repeated articulation movement, retaining BB Gen semantics.
- Fill: phrase-end increase in texture variation, retaining the existing fill-bar rule.
- Rtg2x / Rtg3x / Rtg4x / Rtg8x: retain their existing retrigger probabilities and subdivision behavior; do not repurpose as oscillator levels.
- Phrase / BChnc / A Len / B Len: preserve existing phrase, A/B selection, and timing semantics.
- Level / Pitch / Filter / Rev / Dly: preserve their existing meanings.
- Reverse: reverse the direction of the texture's modulation trajectory (not reverse sample playback).
- Half Speed: preserve the existing half-rate trigger behavior and halve modulation time.
- Stutter: preserve the existing 4x retrigger behavior, with short envelope re-articulation.

## GR!MM ideas to evaluate

Candidate ideas, not copied wholesale:
- Tape-style bounded drift (cheap; first modulation candidate).
- A very small grain/hold buffer only if RAM and CPU budgets allow it.
- Smooth freeze/release of a captured texture as a later optional layer.
- Avoid importing GR!MM's full voice allocator, PHYS engine, or global effects architecture.

## Implementation sequence

1. Baseline: record current BREAK struct size, static RAM/pool use, render cost, and current test/build results.
2. Isolate the sound-source/rendering portion without changing generator decisions or control flow.
3. Implement a minimal oscillator + noise texture voice with a short attack/release and the existing two-voice crossfade.
4. Add deterministic eight-articulation mapping and confirm all eight live keys still work.
5. Reconnect existing Reverse/Half Speed/Stutter semantics.
6. Add bounded drift modulation.
7. Evaluate a small grain/hold buffer only after measured RAM/CPU headroom is known.
8. Run host tests, add tests for trigger traces and voice continuity, build firmware, and inspect image/RAM/pool reports.

## Acceptance criteria

- No changes to 909/808/303 code or behavior.
- Existing generator trigger traces remain identical for identical seeds and parameter values.
- Existing control indices, project format, MIDI mapping, and sequencer integration remain compatible.
- No clicks on trigger changes, bank changes, transport start/stop, or live-key transitions.
- Audio render stays within the measured per-block CPU budget.
- RAM/pool usage is measured and leaves documented headroom.
- The firmware build and host tests pass before a device test is proposed.

## Current status

Only this design note is committed. No DSP source, UI, parameter, project format, or firmware behavior has been changed.
