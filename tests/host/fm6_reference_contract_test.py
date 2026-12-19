#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Guard the reproducible upstream FM6 reference inputs used by CI."""
from pathlib import Path

workflow = Path(".github/workflows/fm6-reference.yml").read_text()
required = (
    "hugelton/Felucca",
    "f5b8b5d84fa322ec662f8918d78701a7366345d9",
    "firmware/engines",
    "9a304aac5b2c29b14f38b8c7777f2dea5531bb92",
    "python3 tools/gen_tables.py build/gen/felucca_tables.h",
    "python3 tools/gen_fm6_patches.py build/gen/felucca_fm6.h",
    "python3 tools/gen_samples.py build/gen/felucca_samples.h",
    "-Ifirmware/hal",
    "-Ifirmware/bsp/chip",
    "-Ifirmware/bsp/boards/fm1",
    "cc -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Ifirmware/bsp/chip -Ifirmware/bsp/boards/fm1",
    "tests/fm6_test.c",
    "tests/host/fm6_felucca_render.c",
    "tests/host/fm6_x0x_render.c",
    "tests/host/fm6_paired_compare.py",
    "tools/gen_fm6_tables.py build/x0x_gen/fm6_tables.h",
    "tools/gen_fm6_patches.py build/x0x_gen/fm6_patches.h",
    "build/fm6_felucca_render",
    "build/fm6_x0x_render",
    "fm6_paired_compare.py",
    "x0x-chord-$index.f32",
    "felucca-chord-$index.i32",
    "metrics-chord-$index.txt",
    "for note in 36 60 84",
    "for velocity in 32 80 127",
    "for mode in retrigger steal",
)
missing = [item for item in required if item not in workflow]
renderer = Path("tests/host/fm6_x0x_render.c").read_text()
lfo_baseline = ("patch[FM6_FP_LPMD] = 0;", "patch[FM6_FP_LAMD] = 0;", "FM6_NOTE", "FM6_VELOCITY", "int retrigger =", "int steal =")
missing_renderer = [item for item in lfo_baseline if item not in renderer]
if missing or missing_renderer:
    raise SystemExit("FM6 reference CI contract missing: " + ", ".join(missing + missing_renderer))
print("FM6 reference CI contract: pinned upstream, render endpoints, and neutral original-LFO baseline: ok")
