#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Host tests for the procedural Dub Techno Break engine.
set -e
cd "$(dirname "$0")/../.."
mkdir -p build
CFLAGS="-O2 -ffp-contract=off -Wall -Wextra -Wdouble-promotion -Werror"
cc $CFLAGS -std=c99 -pedantic -Ifirmware/src -c firmware/src/dsp/breaks.c -o build/breaks_host.o
cc $CFLAGS -std=c99 -pedantic tests/host/dub_breaks_test.c -lm -o build/dub_breaks_test
./build/dub_breaks_test
echo "breaks: all ok"
