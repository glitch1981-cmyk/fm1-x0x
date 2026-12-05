#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Host tests for original BB Gen / ADPCM playback and the independent Dub layer.
set -e
cd "$(dirname "$0")/../.."
mkdir -p build
CFLAGS="-O2 -ffp-contract=off -Wall -Wextra -Wdouble-promotion -Werror -DM_PI=3.14159265358979323846"
cc $CFLAGS -std=c99 -pedantic tests/host/breaks_test.c -lm -o build/breaks_test
./build/breaks_test
cc $CFLAGS -std=c99 -pedantic tests/host/dub_breaks_test.c -lm -o build/dub_breaks_test
./build/dub_breaks_test
echo "breaks: all ok"
