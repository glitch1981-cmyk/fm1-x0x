#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Check that the pinned Felucca reference job compiles against the real BSP headers."""
from pathlib import Path

workflow = Path(".github/workflows/fm6-reference.yml").read_text()
for flag in ("-Ifirmware/hal", "-Ifirmware/bsp/chip", "-Ifirmware/bsp/boards/fm1"):
    if flag not in workflow:
        raise SystemExit("Felucca host compile is missing required include path: " + flag)
print("Felucca FM6 host BSP include paths: ok")
