#!/usr/bin/env bash
# soak.sh OUT -- a whole round on the Channel F's live rig (rig.sh), its
# screens recorded as it goes and held to the server's model of them
# (server/cmd/chfcheck): 0 wrong, no resync and 0 early strobes is the gate.
#
#   DEVSET=holes=3,bots=7,play=1,clock=0    the round (golfd -devset)
#   COURSE=1                                the host steps on that many courses first
#   PLAY=0                                  nobody plays: the shot clock does (clock=1)
#   STEP=20                                 frames between two screens recorded
#   LIMIT=560                               seconds, at most
#   CHFSIM_MACHINE=sabavdpl CHFSIM_CLOCK=2000000    a PAL console
#
# RIG= as rig.sh's: one for each soak that runs at the same time. BUILD=1
# builds the image first.
set -euo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
mkdir -p "$1"
OUT=$(cd "$1" && pwd)
rm -f "$OUT/rec.bin"
{ printf 'PLAY = %s; STEP = %s\n' "${PLAY:-2}" "${STEP:-20}"; cat "$HERE/tools/chfrig/soak.lua"; } > "$OUT/soak.lua"
{
    printf 'waitfor ASKUP 1 2400\nwait 30\npad push\n'     # PLAY or WATCH: PLAY
    printf 'waitfor SHOWN 1 2400\nwait 120\n'
    for ((turn = 0; turn < ${COURSE:-0}; turn++)); do printf 'pad right\nwait 90\n'; done
    printf 'pad push\nwaitfor SHOWN 2 1200\nlua %s\n' "$OUT/soak.lua"
} > "$OUT/soak.txt"
ROM=$(realpath -m "${ROM:-$HERE/build/channelf-rig/golf.bin}")
export ROM CHFSIM_SECONDS=${LIMIT:-560}
timeout $((CHFSIM_SECONDS + 20)) "$HERE/tools/chfrig/rig.sh" "$OUT/soak.txt" "$OUT" | tee "$OUT/soak.log"
( cd "$HERE/server" && go run ./cmd/chfcheck "${LST:-$(dirname "$ROM")/obj/golf.lst}" "$OUT/rec.bin" )
if ! grep -q "round over" "$OUT/soak.log"; then
    echo "soak.sh: the round was not played to its end" >&2
    exit 1
fi
