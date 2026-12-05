# Dub Break validation notes

- The four-bar chord order is checked in the host DSP test.
- A sequencer pin is checked to select its requested chord degree.
- Repeated renders with identical controls are checked for identical sample hashes.
- Pitch transposition is checked by comparing render hashes.
- The full X0X host simulator is built to verify the unchanged engine integration.

Target firmware packaging and physical FM-1 playback are still pending.
