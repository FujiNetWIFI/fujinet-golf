#!/usr/bin/env bash
# build.sh -- tools/a26sim/vprobe against the FujiNet Go 2600 desktop's core
# (DESKTOP, default ~/Workspace/fujinet-go-atari2600-desktop; BUILD, default
# its build-pin: the release's own Stella).
set -euo pipefail
cd "$(dirname "$0")"
DESKTOP=${DESKTOP:-$HOME/Workspace/fujinet-go-atari2600-desktop}
BUILD=${BUILD:-$DESKTOP/build-pin}
g++ -O1 -I"$DESKTOP/core/include" -x c++ vprobe.c -x none \
    "$BUILD/core/liba2600_session.a" "$BUILD/core/libstella_core.a" \
    $(pkg-config --libs sdl3 2>/dev/null || echo -lSDL3) -lpthread -ldl -lz -o vprobe
echo "built $(pwd)/vprobe"
