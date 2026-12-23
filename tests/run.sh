#!/bin/sh
# Unit tests that need no Mac: sh tests/run.sh   (on a Mac also: make -C mac test-driver test-etad)
# Sending to a real receiver is tested in ETA (tests/ci_loopback.sh), which has both ends.
set -e
cd "$(dirname "$0")/.."
OUT=${TMPDIR:-/tmp}/eta-sender-tests; mkdir -p "$OUT"
SAN=${SAN:-address,undefined}
CC="${CC:-cc} -std=c11 -Wall -Wextra -Werror -I eta-protocol/common -fsanitize=$SAN -fno-sanitize-recover=all -g"
$CC tests/test_drv_point.c -o "$OUT/test_drv_point"
for t in drv_point; do echo "== $t"; "$OUT/test_$t"; done
