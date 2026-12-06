#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
CC="${CC:-cc}"
OUT=build/host
mkdir -p "$OUT"
"$CC" -std=c99 -O2 -ffp-contract=off -Wall -Wextra -Wdouble-promotion -Werror \
    -Ifirmware/src/dsp -o "$OUT/drone_test" tests/host/drone_test.c firmware/src/dsp/drone.c -lm
"$OUT/drone_test"
