#!/bin/sh
# Everything eta-sender's Mac check does, on GitHub and on the owner's Mac (ETA's packaging/mac-updates.sh).
# It installs nothing.
set -eux
cd "$(dirname "$0")/.."
sh tests/run.sh
make -C mac
make -C mac test-driver test-etad test-panel test-host
make -C mac ARCH=x86_64 OUT=build/x86_64   # cross-compiled, not run
make -C linux eta-send-mac
