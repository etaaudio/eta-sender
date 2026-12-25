#!/bin/sh
# Unit tests that need no Mac: sh tests/run.sh   (on a Mac also: make -C mac test-driver test-etad)
# Sending to a real receiver is tested in ETA (tests/ci_loopback.sh), which has both ends.
set -e
cd "$(dirname "$0")/.."
OUT=${TMPDIR:-/tmp}/eta-sender-tests; mkdir -p "$OUT"
SAN=${SAN:-address,undefined}
CC="${CC:-cc} -std=c11 -Wall -Wextra -Werror -I eta-protocol/common -fsanitize=$SAN -fno-sanitize-recover=all -g"
$CC tests/test_drv_point.c -o "$OUT/test_drv_point"
$CC -O2 tests/test_drv_clock.c -o "$OUT/test_drv_clock" -lm
P=eta-protocol/common
$CC -Wno-unused-function -I linux/eta-send -I windows tests/test_switch_send.c $P/eta_proto.c $P/eta_timeline.c $P/eta_clock.c $P/eta_testsignal.c $P/eta_format.c $P/eta_conf.c -lm -o "$OUT/test_switch_send"
for t in drv_point drv_clock switch_send; do echo "== $t"; "$OUT/test_$t"; done
