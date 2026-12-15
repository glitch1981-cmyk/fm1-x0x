#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Shape and range checks for the generated FM6 factory voice patches."""
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
GEN = ROOT / "tools" / "gen_fm6_patches.py"

with tempfile.TemporaryDirectory() as tmp:
    out = Path(tmp) / "fm6_patches.h"
    subprocess.run([sys.executable, str(GEN), str(out)], check=True)
    source = out.read_text()

assert "#define FM6_NFACTORY 8" in source
for name, count in (("FM6_INIT_VOICE", 155), ("FM6_FACTORY_VOICE", 8 * 155)):
    if name == "FM6_INIT_VOICE":
        match = re.search(r"FM6_INIT_VOICE\[155\]\s*=\s*\{(.*?)\};", source, re.S)
    else:
        match = re.search(r"FM6_FACTORY_VOICE\[8\]\[155\]\s*=\s*\{(.*?)\n\};", source, re.S)
    assert match, f"{name}: missing or incorrect declaration"
    values = [int(v) for v in re.findall(r"\b\d+\b", match.group(1))]
    assert len(values) == count, f"{name}: expected {count} values, got {len(values)}"
    assert all(0 <= v <= 126 for v in values), f"{name}: byte outside 7-bit patch range"

print("FM6 factory patch generator: ok")
