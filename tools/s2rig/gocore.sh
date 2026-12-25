#!/usr/bin/env bash
# gocore.sh -- the client on FujiNet Go Studio II's core (its FujiNet runs in
# the same process): a private golfd in a network namespace of its own, the
# desktop app's studio2_drive with a script of presses and shots.
#
#   tools/s2rig/gocore.sh OUTDIR WORD...      (words: studio2_drive.c)
#
# DRIVE: the program (default the newest build of ~/Workspace's checkout).
# Uses build/studio2-rig/golf.st2, whose server is 127.0.0.1:9914.
set -euo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
OUT=$(realpath -m "$1"); shift
DRIVE=${DRIVE:-$(command ls -t "$HOME"/Workspace/fujinet-go-studio2-desktop/build-*/core/tests/studio2_drive | head -1)}
mkdir -p "$OUT/tmp"
( cd "$HERE/server" && go build -o "$OUT/golfd" ./cmd/golfd )
export HERE OUT DRIVE DEVSET=${DEVSET-holes=3,bots=1,clock=0} TMPDIR=$OUT/tmp
exec unshare -rnm bash -c '
    ip link set lo up
    mount -t tmpfs tmpfs /dev/input 2>/dev/null || true
    for h in /dev/hidraw*; do [ -e "$h" ] && mount --bind /dev/null "$h" 2>/dev/null || true; done
    "$OUT/golfd" -stream :9914 -seed 7 -devset "$DEVSET" > "$OUT/server.log" 2>&1 &
    trap "kill -9 $! 2>/dev/null; true" EXIT
    cd "$OUT" && SDL_AUDIODRIVER=dummy "$DRIVE" --cart "$HERE/build/studio2-rig/golf.st2" "$*"
' gocore "$@"
