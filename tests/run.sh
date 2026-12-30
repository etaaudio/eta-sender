#!/bin/sh
# Unit tests that need no Mac: sh tests/run.sh   (on a Mac also: make -C mac test-driver test-etad)
# Sending to a real receiver is tested in ETA (tests/ci_loopback.sh), which has both ends.
set -e
cd "$(dirname "$0")/.."
sh tests/again_test.sh   # what the Mac's tests in real time are run by
OUT=${TMPDIR:-/tmp}/eta-sender-tests; mkdir -p "$OUT"
SAN=${SAN:-address,undefined}
CC="${CC:-cc} -std=c11 -Wall -Wextra -Werror -I eta-protocol/common -fsanitize=$SAN -fno-sanitize-recover=all -g"
$CC tests/test_drv_point.c -o "$OUT/test_drv_point"
$CC -O2 tests/test_drv_clock.c -o "$OUT/test_drv_clock" -lm
P=eta-protocol/common
$CC -Wno-unused-function -I linux/eta-send -I windows tests/test_switch_send.c $P/eta_proto.c $P/eta_timeline.c $P/eta_clock.c $P/eta_testsignal.c $P/eta_format.c $P/eta_conf.c -lm -o "$OUT/test_switch_send"
if [ "$(uname)" = Linux ]; then   # songs sent ahead, receiver updates, network interfaces: the real player
    X=eta-protocol/third_party
    $CC -Wno-unused-function -DETA_SEND_UPDATES -D_GNU_SOURCE -I linux/eta-send -I windows -I mac/Daemon -I $X/monocypher -I $X/sha-2 "-DPIECE=((size_t)16384)" "-DROOM=(mem_room()*0)" -DGIVE_UP=300 tests/test_ahead_send.c \
        linux/eta-send/player.c linux/eta-send/updates.c mac/Daemon/update.c $P/eta_update.c $X/monocypher/monocypher.c $X/monocypher/monocypher-ed25519.c $X/sha-2/sha-256.c \
        $P/eta_decode.c $P/eta_flac.c $P/eta_proto.c $P/eta_timeline.c $P/eta_clock.c $P/eta_testsignal.c $P/eta_format.c $P/eta_conf.c -lm -lpthread -o "$OUT/test_ahead_send"
    W="$OUT/win"; mkdir -p "$W"   # ETA Direct and the ETA tab of Windows: tests/win_stub.h is every Windows header they include
    for h in windows winsock2 afunix commctrl prsht shlobj setupapi newdev initguid mmdeviceapi audioclient functiondiscoverykeys_devpkey ksmedia; do echo '#include "win_stub.h"' > "$W/$h.h"; done
    $CC -D_GNU_SOURCE -I "$W" -I tests -I windows tests/test_direct.c windows/source_drv.c $P/eta_format.c $P/eta_proto.c -lm -o "$OUT/test_direct"
    $CC -D_GNU_SOURCE -I "$W" -I tests -I windows tests/test_proppage.c -o "$OUT/test_proppage"
    $CC -D_GNU_SOURCE -I "$W" -I tests -I windows tests/test_eta_driver.c -o "$OUT/test_eta_driver"
    $CC -D_GNU_SOURCE -I "$W" -I tests -I windows tests/test_loopback.c $P/eta_format.c $P/eta_proto.c -lm -o "$OUT/test_loopback"
    $CC -D_GNU_SOURCE -I linux/eta-send tests/test_up.c linux/eta-send/player.c $P/eta_decode.c $P/eta_flac.c $P/eta_format.c $P/eta_proto.c -lm -lpthread -o "$OUT/test_up"
    more="up ahead_send direct proppage eta_driver loopback"
fi
$CC -O2 tests/test_wma.c mac/Daemon/wma/Wma.c -lm -o "$OUT/test_wma"
for t in drv_point drv_clock switch_send wma ${more:-}; do echo "== $t"; "$OUT/test_$t"; done
