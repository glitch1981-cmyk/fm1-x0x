#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
CC="${CC:-cc}"
OUT=build/host
mkdir -p "$OUT"
"$CC" -std=c99 -O2 -ffp-contract=off -Wall -Wextra -Werror \
    -Ifirmware/src/dsp -o "$OUT/clay_test" tests/host/clay_test.c firmware/src/dsp/clay.c firmware/src/dsp/clay_form.c -lm
"$OUT/clay_test"
"$CC" -std=c99 -O2 -ffp-contract=off -Wall -Wextra -Werror \
    -Ifirmware/src/dsp -o "$OUT/clay_form_test" tests/host/clay_form_test.c firmware/src/dsp/clay_form.c
"$OUT/clay_form_test"
"$CC" -std=c99 -O2 -ffp-contract=off -Wall -Wextra -Werror \
    -Ifirmware/src/dsp -o "$OUT/clay_drone_test" tests/host/clay_drone_test.c firmware/src/dsp/clay.c firmware/src/dsp/clay_form.c firmware/src/dsp/drone.c -lm
"$OUT/clay_drone_test"
