#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The engine's tests on the PC. (-fno-sanitize=shift: fastmath.h shifts negative values left on purpose.)
set -e
cd "$(dirname "$0")/.."
mkdir -p build
${CC:-gcc} -std=gnu11 -O2 -ffp-contract=off -Wall -Wno-misleading-indentation -Iapp/dsp -Iplatform/fm1-base/include \
    -fsanitize=address,undefined -fno-sanitize=shift -fno-sanitize-recover=undefined tests/engine_test.c -lm -o build/engine_test
# the parts do not depend on each other: run at once, each to its own log
pids=""
for t in pitch limits hour; do build/engine_test $t > build/test_$t.log 2>&1 & pids="$pids $!"; done
rc=0
for p in $pids; do wait $p || rc=1; done
cat build/test_pitch.log build/test_limits.log build/test_hour.log
exit $rc
