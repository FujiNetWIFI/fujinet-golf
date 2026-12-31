#!/usr/bin/env bash
# build.sh -- tools/a26sim/vprobe against the FujiNet Go 2600 desktop's core
# (DESKTOP, default ~/Workspace/fujinet-go-atari2600-desktop; BUILD, default
# its build-pin: the release's own Stella). LAG=1: vprobe-lag, the same with
# a cartridge that takes the real one's time (mklag.py: FNLAG_*).
set -euo pipefail
cd "$(dirname "$0")"
DESKTOP=${DESKTOP:-$HOME/Workspace/fujinet-go-atari2600-desktop}
BUILD=${BUILD:-$DESKTOP/build-pin}
NAME=vprobe
LAGOBJ=()
if [ "${LAG:-0}" = 1 ]; then
    NAME=vprobe-lag
    WORK=$(mktemp -d)
    trap 'rm -rf "$WORK"' EXIT
    python3 mklag.py "$DESKTOP/core/stella-generated/src/emucore/CartFUJI.cxx" "$WORK/CartFUJI.cxx"
    # the flags this very file was compiled with
    RULE=$(grep -A9 "^build core/.*/CartFUJI.cxx.o:" "$BUILD/build.ninja")
    flags() { sed -n "s/^  $1 = //p" <<< "$RULE" | head -1; }
    eval "g++ $(flags DEFINES) $(flags INCLUDES) $(flags FLAGS) -c '$WORK/CartFUJI.cxx' -o '$WORK/CartFUJI.o'"
    LAGOBJ=(-x none "$WORK/CartFUJI.o")
fi
g++ -O1 -I"$DESKTOP/core/include" -x c++ vprobe.c "${LAGOBJ[@]}" -x none \
    "$BUILD/core/liba2600_session.a" "$BUILD/core/libstella_core.a" \
    $(pkg-config --libs sdl3 2>/dev/null || echo -lSDL3) -lpthread -ldl -lz -o "$NAME"
echo "built $(pwd)/$NAME"
