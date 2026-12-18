# FM-1 post-build sequencer and shared-LFO acceptance
Date: 2026-12-18
Repository: `glitch1981-cmyk/fm1-x0x`
Branch: `work`

## Verified checkpoint

- Branch head at review time: `04e0577c0ceaaedb79a11c0ffcc69c659c269a84` (documentation-only follow-up).
- Firmware source/build commit: `4ea42fc1b6fe96373a01d72bd96579947e308cf9`.
- Actions run `50379452675` (FM6 DSP host tests): `host` and `emulator-ui` passed.
- Actions run `50379453063` (Build and attest firmware): firmware build, repository test command, checksum generation, provenance attestation and verification passed.
- Artifact ID: `17262893391`; package `x0x.fwsc` SHA-256: `55b27d3132e90b8e63d8562d73c4a04d074a3b940c874738bc585d252ef6aed0`.
- Target identity: `FM-1_900`; image 372,296 B; package 609,682 B.
- Static RAM `.data + .bss`: 97,816 / 98,304 B (488 B free).
- DSP POOL: 335,700 / 344,064 B (8,364 B free).
- No physical FM-1 installation or listening test has been performed.

## FM6 sequencer coverage confirmed in current source and passing CI

Host sequencer tests cover:
- Six-note chord triggering, velocity and gate timing, Stop release.
- NOTE -> TIE -> REST, including no retrigger and velocity-bit masking.
- Random-direction destination look-ahead and loop-length reduction.
- Reverse and ping-pong TIE playback.
- Live TIE-to-REST edits and queued pattern-cue release.
- Eight-byte `fm6_step_t` serialization size.

Browser-emulator tests cover:
- Independent FM6 edit cursor and playhead, bank navigation and cursor bounds.
- NOTE-to-TIE hold gesture and clearing a TIE tail without deleting its source chord.
- CHORD page note, velocity and gate editing.
- REC chord entry, duplicate-note handling, all six chord slots, default velocity/gate.
- Live REC writes to the running playhead without moving the edit cursor.
- Short LFO press remains MIX; long press opens the MOD LFO page.

The automated sequencer/emulator checks pass. Physical key/encoder timing and live performance behavior remain unverified on the device.

## Shared LFO source state

The common `x0x_lfo_t` is already connected to FM6, the remaining 303 and TR-909. Each instrument has independent settings and phase. The common controls are Rate 0..127, Depth 0..127, Sine/Triangle/Square and a destination adapter. Depth=0 is intended to be an exact native-sound no-op.

The UI and persistence fields exist for all three parts. LFO updates are sent through `engine_lfo_set()` and the audio command queue; the audio consumer applies them to the DSP instances. The target build above includes this integrated source.

## Remaining acceptance work — do not assume complete

1. Add explicit save/load round-trip tests for all four LFO values on FM6, 303 and 909.
2. Add backward-compatibility tests for historical `sound_t` payload lengths; missing LFO fields must load as Rate=64, Depth=0, Sine, Pitch.
3. Stress the command queue with simultaneous and repeated LFO updates across all parts. Current queue is 1024 entries; the ISR drains at most 64 per render call, and `cq_put()` drops commands when full. Verify the final DSP configuration after overload and ensure no stuck or stale state.
4. Compare FM6 rendered output against the pinned Felucca reference with its legacy LFO neutralized, using matched patch, notes, velocity, sample rate and render length.
5. Install the verified package on a physical FM-1 and test boot, all three parts, FM6 chord recording/playback/TIE editing, per-part LFO controls, save/load, transport and audio stability.

## Resource constraint

Only 488 bytes of static RAM remain in this target build. Avoid new static buffers, lookup tables or queue growth. Prefer bounded tests and reuse existing state/storage. Rebuild and remeasure after every memory-affecting change.

## Next order

Close LFO persistence/migration and command-queue stress coverage first, then run the pinned Felucca FM6 reference comparison. Do not expand DSP features or increase queue/storage allocations before the resource and regression checks pass. Physical FM-1 acceptance remains the final gate.
