# X0X for the M-VAVE FM-1

X0X is a groovebox firmware for the M-VAVE FM-1. The current `clay-port-work` architecture contains a TR-909 drum machine, two TB-303-style bass instruments, a Drone voice and the CLAY gesture/modulation engine. The former 808 drum machine and BREAK/sample-loop instrument have been removed from this branch.

The instruments share a 32-step pattern sequencer, song mode, motion recording, stereo mixer, reverb, tape delay and master processing. The 909 and both 303 engines are retained; CLAY provides gesture-driven modulation.

## Current architecture

| Part | Role |
|---|---|
| 909 | Main drum machine; 11 voices |
| 303 A / 303 B | Two independent acid-bass lines with TB-3PO pattern generation |
| Drone | Continuous evolving tonal voice |
| CLAY | Gesture and modulation engine integrated with the Drone voice |

There is no 808 engine, BREAK player, break-loop sample slot system, or break upload workflow in this branch.

X0X is based on [Felucca](https://github.com/hugelton/Felucca) by Leo Kuroshita (Hügelton Instruments). It retains the FM-1 hardware layer, USB, update loader, installer and storage foundations while adapting the instrument layer.

## Build and test

[BUILDING.md](BUILDING.md) explains the toolchain.

```sh
X0X_SKIP_SCENARIOS=1 tests/run_tests.sh  # unit, DSP, sequencer, storage and host-app tests
./build.sh              # build the firmware package (requires the JieLi toolchain and SDK)
```

`host/x0x_host` runs the app in a desktop simulator from scripts in `tests/scenarios/`. It can produce audio and screenshots for regression checks.

## Manual

[The manual](docs/MANUAL.md) describes the earlier X0X instrument set and is not yet updated for this branch. In particular, its 808 and BREAK sections do not describe the current firmware.

## Licence and credits

X0X is GPL-3.0-only, like Felucca and the 9W9-derived 909. Open303 (by Robin Schmidt) is MIT. The 909's hi-hat, ride and crash samples come from ER-99 (Matthew Cieplak, GPL-3.0). The fonts are Barlow Semi Condensed and Terminus (SIL OFL 1.1).

The second-core approach follows work by keremimo's [Melodee](https://github.com/keremimo/melodee) and zednaked's [Jangada](https://github.com/zednaked/jangada).

M-VAVE and FM-1 are trademarks of their owners, and TR-909 and TB-303 are Roland trademarks. X0X is not affiliated with or endorsed by M-VAVE, Roland or Hügelton Instruments.
