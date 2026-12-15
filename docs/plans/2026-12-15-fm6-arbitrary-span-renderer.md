# FM6 arbitrary-span renderer — control and event semantics

Date: 2026-12-15
Status: corrected design; supersedes the initial shared-frame sketch where it conflicts with this document.

## Source behavior verified

The Felucca wrapper calls `fm6_block()` once per part block to update the shared LFO, then calls `fm6_render()` once per active voice. Each `fm6_render()` calls `fm6_note_compute()` once. That function advances each operator envelope and the pitch envelope once per control block, computes the operator frequency/level targets, and invokes the 32-sample algorithm renderer.

The operator renderer ramps gain from the previous block value to the new target over exactly 32 samples. Its phase and feedback state are advanced through those 32 samples. The LFO is shared per part and advances once per block. The wrapper rejects any render length other than 32.

Therefore, a single shared global frame cursor is not sufficient to describe every voice after a note event occurs between X0X render boundaries. A note may begin or be released at an arbitrary sample, and its envelope/control frame must be restarted without disturbing the phase or envelope clocks of other active voices.

## Renderer architecture

Use a persistent **per-voice 32-sample control frame**, plus a persistent **per-part LFO control state**.

### Per-voice state

Extend the note/operator state with:
- `frame_pos` in 0..31;
- each operator's `gain_start` and `gain_target` for the current frame;
- the current operator frequency and existing phase/feedback state;
- the current frame's pitch/modulation values needed by the operator renderer.

At the start of a voice frame:
1. Call the existing note-control calculation once: advance its six amplitude envelopes and pitch envelope, and calculate each operator's frequency and target level.
2. Save each operator's previous output gain as `gain_start`; calculate and save the new `gain_target`.
3. Set `frame_pos = 0`.

For an arbitrary render request, render only:
`min(requested_length, 32 - frame_pos)` samples.
The operator kernel must accept an offset and count. Its gain ramp must use the same 32-sample integer increment as the original path, starting at the exact absolute frame offset; it must not restart or re-divide the ramp at each caller boundary. Advance phase and feedback only for the samples actually rendered. When `frame_pos` reaches 32, prepare the next voice frame.

This keeps every voice's envelope and operator-control cadence independent of X0X's variable render-span partitioning.

### Per-part LFO state

Keep the LFO shared by the DX7 part, as in Felucca. Advance its sample and delay state on its own persistent 32-sample cadence. A render-call boundary must not advance or reset it.

A note-on resets the patch's LFO delay/sync state using the existing `fm6_lfo_key()` semantics. Refresh the part LFO value at that event so the new note starts with the reset LFO state; all other voices on the part observe the same shared LFO from that point onward. Do not give each voice an independent LFO.

### Exact event semantics

- **Note-on:** allocate/init the voice at the exact X0X event sample, initialize its oscillator/feedback state according to fresh/retrigger rules, reset that voice's 32-sample frame origin to the event sample, and prepare its first control frame immediately. Its first rendered sample is the event sample.
- **Note-off:** apply `fm6_note_key(..., 0)` at the exact event sample, reset that voice's control-frame origin there, and prepare the release frame immediately. The release ramp therefore begins at the event sample rather than waiting for the next X0X or LFO boundary.
- Other voices keep their own frame positions and are not reset by a note event on a different voice.
- Voice stealing, repeated pitches, overlapping notes, stop, mute, panic, pattern changes, and project load must use stable note identity and must not leave a stuck voice.

Resetting the affected voice's frame origin on note-on/note-off is an intentional adaptation for X0X's sample-accurate event model. At events exactly on a 32-sample boundary, the result must match the original Felucca path. Mid-frame event behavior is validated separately and documented as the X0X adaptation.

## Operator kernel refactor

Refactor the current fixed loops to accept `offset` and `count`:
- Compute the original rounded 32-sample gain increment once per voice frame.
- Initialize the local gain at the same repeated-addition value it would have at `offset`; preserve integer rounding.
- Run only `count` samples.
- Advance the oscillator phase by exactly `count * freq`.
- Advance the feedback delay by exactly the rendered samples.
- Keep the algorithm buses local to each rendered subrange, preserving the original bus `has[]` initialization/add semantics.

The original 32-sample render path must remain available in host tests as the reference. Do not implement arbitrary spans by padding, rounding event positions, or rendering/discarding samples before an event.

## Regression tests

1. Compare original and refactored renders for events on 32-sample boundaries, including all 32 algorithms, feedback, fixed/ratio operators, velocity scaling, pitch envelope, LFO, and envelope stages.
2. Render the same continuous note using partitions 1, 7, 13, 31, 32, 33 and mixed partitions. Samples and final DSP state must be invariant to caller partitioning.
3. Inject note-on and note-off at each offset 0..31. Verify silence before note-on, first note sample at the event, release beginning at the event, and continuity of unaffected voices.
4. Verify phase, feedback, LFO and envelope state after many irregular partitions against an equivalent uninterrupted render.
5. Test retrigger, overlapping/repeated notes, voice stealing, stop, mute, panic, pattern change, and project reload.
6. Measure CPU and RAM on FM-1 for one through six voices, then with 303, 909, shared FX and master active.

## Integration constraints

- Keep X0X's sequencer and transport. Never quantize its event positions to 32-sample boundaries.
- The FM6 module must own all voice state in the audio context. Main-loop patch changes must be published through an X0X-safe handoff.
- Keep the Apache-2.0 license and all upstream copyright/attribution notices on the msfa-derived core.
- Keep Felucca's GPL-3.0-only wrapper attribution for any adapted wrapper logic, but do not import Felucca's application types, editor framework, or sequencer.
- Generate only the minimal FM6 tables needed by X0X; do not introduce a dependency on the complete Felucca-Engines submodule solely for table generation.
- Do not remove existing instruments or alter project/storage formats in this DSP milestone.

## Acceptance gate

The DSP adapter is not ready for sequencer/UI integration until:
- boundary-aligned output matches the original 32-sample reference;
- arbitrary render partitioning is invariant;
- note-on/note-off take effect at their exact event samples;
- all host tests pass;
- target CPU/RAM measurements are recorded.
