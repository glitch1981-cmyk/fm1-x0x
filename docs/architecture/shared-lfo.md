# Shared LFO architecture decision

Date: 2026-12-17
Repository: `glitch1981-cmyk/fm1-x0x`
Branch: `work`

## Accepted direction

Use one small reusable LFO implementation across FM6, the remaining 303 and TR-909. "Shared" means shared code and control vocabulary, not a global phase or modulation signal. Each instrument owns independent configuration and phase. The 909 owns one LFO state for the part and routes it only to the selected drum voice.

## Common controls

- Rate: 0..127
- Depth: 0..127
- Waveform: Sine, Triangle, Square
- Destination: instrument-specific adapter
- Depth=0: exact native-sound no-op and default disabled state

No modulation matrix, key-sync, delay, tempo sync or additional waveforms in the shared layer.

## Instrument destinations

- FM6: Pitch, Timbre (modulator level), Amp (existing operator AMS sensitivity).
- 303: Pitch (temporary oscillator-increment multiplier), Filter (temporary cutoff offset), Amp (temporary amplitude scaling).
- TR-909: Tune/Pitch, Drive/Timbre, Amp. The target is the selected drum voice only; KIT is never a target. RS/CP Tune maps to their filter centre because those voices do not have oscillator pitch.

Adapters must not overwrite stored native sound parameters. Each destination is bounded and tested at the instrument's audio update boundary.

## UI and audio ownership

Each part has a common Rate/Depth/Wave/Dest page with instrument-specific destination labels. Short LFO press remains the MIX shortcut; a hold of at least 500 ms opens the selected part's LFO page. LFO updates travel through `engine_lfo_set()` and the existing audio command queue. The audio ISR alone updates DSP LFO state.

## Persistence

`sound_t` stores independent settings for FM6, 303 and 909. Older sound payloads missing newer fields migrate to Rate=64, Depth=0, Sine, Pitch. Depth=0 is the disabled/default state; there is no separate persisted Enable field. Clamp values to Rate/Depth 0..127, Wave 0..2 and Destination 0..2.

## Verified source/test status

- Generic LFO primitive: `firmware/src/dsp/lfo.h`.
- FM6 consumer: legacy Felucca LFO runtime removed; simplified LFO is sole FM6 LFO.
- 303 consumer: `bass303_t` owns its LFO; Pitch/Filter/Amp adapters are implemented.
- 909 consumer: `drum909_t` owns its LFO and selected voice target; Tune/Drive/Amp adapters are implemented.
- Host tests: generic LFO, 303 LFO, 909 LFO and 303/909 golden DSP hash are included in `tests/run_tests.sh`.
- UI pages and queue routing are present for all three parts.
- Old projects missing the appended LFO fields default to Depth=0.
- Host/emulator CI on commit `72c8fbf1fda922437367e6920c3e1a87b8a76078` passed (run `50143506099`).

## Open acceptance gates

- AC79 firmware build and current three-consumer RAM/DSP-pool/CPU report. The corresponding build run `50143506392` was cancelled; previous FM6-only figures must not be reused as current totals.
- Dedicated persistence migration/round-trip and command-queue stress tests.
- Pinned Felucca FM6 reference-render comparison.
- Physical FM-1 test and listening. Not yet performed.

See `docs/audits/2026-12-17-lfo-303-909-destination-audit.md` for the implementation audit and test matrix.
