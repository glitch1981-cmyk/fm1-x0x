#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
set -eu
cd "$(dirname "$0")/../.."
mkdir -p build/host
cc -std=c99 -O2 -Wall -Wextra -Werror -ffp-contract=off \
  -Ifirmware/src/seq -Ifirmware/src/dsp \
  tests/host/drum_gen_test.c firmware/src/seq/drum_gen.c \
  -o build/host/drum_gen_test
build/host/drum_gen_test
