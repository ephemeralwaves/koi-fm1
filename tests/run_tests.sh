#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The engine's tests on the PC. (-fno-sanitize=shift: fastmath.h shifts negative values left on purpose.)
set -e
cd "$(dirname "$0")/.."
mkdir -p build
${CC:-gcc} -std=gnu11 -O2 -ffp-contract=off -Wall -Wno-misleading-indentation -Iapp/dsp -Iplatform/fm1-base/include \
    -fsanitize=address,undefined -fno-sanitize=shift -fno-sanitize-recover=undefined tests/engine_test.c -lm -o build/engine_test
${CC:-gcc} -std=gnu11 -O2 -w -Iapp -Iapp/dsp -Iplatform/fm1-base/include -fsanitize=address,undefined -fno-sanitize=shift -fno-sanitize-recover=undefined \
    tests/swim_test.c -lm -o build/swim_test
${CC:-gcc} -std=gnu11 -O2 -w -Iapp/dsp -Iplatform/fm1-base/include tests/loon_rooms.c -lm -o build/loon_rooms
# the parts do not depend on each other: run at once, each to its own log
pids=""
for t in voice play chord instr loops limits; do build/engine_test $t > build/test_$t.log 2>&1 & pids="$pids $!"; done
build/swim_test > build/test_swim.log 2>&1 & pids="$pids $!"
for t in 0 1 2; do build/loon_rooms $t 3 > build/test_rooms$t.log 2>&1 & pids="$pids $!"; done
rc=0
for p in $pids; do wait $p || rc=1; done
cat build/test_voice.log build/test_play.log build/test_chord.log build/test_instr.log build/test_loops.log build/test_limits.log build/test_swim.log build/test_rooms?.log
exit $rc
