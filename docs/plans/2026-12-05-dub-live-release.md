# Dub Break live-key release

The Break live-key layer follows the original held-key behavior: while transport is stopped, a held MIDI/live key opens a chord voice; releasing the final held key clears its synth envelopes and pending percussion retriggers. The output gate then closes with the existing short ramp.

This keeps MIDI CC 120/123 All Sound Off / All Notes Off from leaving a long procedural-synth tail. Sequencer-triggered stabs while transport is running retain their natural decay.
