#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
CC="${CC:-cc}"
OUT=build/host
mkdir -p "$OUT"
"$CC" -std=c99 -O2 -ffp-contract=off -Wall -Wextra -Werror \
    -Ifirmware/src/dsp -o "$OUT/clay_test" tests/host/clay_test.c firmware/src/dsp/clay.c -lm
"$OUT/clay_test"
