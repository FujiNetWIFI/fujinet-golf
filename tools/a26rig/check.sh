#!/usr/bin/env bash
# check.sh OUTDIR NAME... -- hold what the rig's probe saved to what the
# server sent (rig.sh's tap): for each NAME, the dump NAME.mem (pNAME) and
# the two frames NAME.ppm and NAMEb.ppm (sNAME r1 sNAMEb: the rows of words
# are drawn half a frame each). The planes' rows byte for byte, the STATE
# the client keeps, a played shot's ball (server/cmd/vcscheck); and the
# whole picture, colour clock for colour clock, against the server's
# painter (tools/a26sim/refcheck.py; NAME-diff.png shows where). PAL=1: a
# PAL console's. Ends with 1 if anything differs.
set -uo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
OUT=$(realpath "$1"); shift
RIG=$(realpath -m "${RIG:-$HERE/build/rig-a26}")
fail=0
# one TALK: TALK names the tap's commentary the row shows, if it shows one
one() {
    ( cd "$HERE/server" && TALK=$2 "$RIG/vcscheck" -tap "$OUT/tap" -dump "$OUT/$1.mem" -all "$OUT/$1.all" ${PAL:+-pal} ) || return 1
    if [ -f "$OUT/$1.all" ] && [ -f "$OUT/${1}b.ppm" ]; then
        python3 "$HERE/tools/a26sim/refcheck.py" "$OUT/$1.ppm" "$OUT/$1.all" "$OUT/$1-diff.png" "$OUT/${1}b.ppm" || return 1
    fi
}
for name in "$@"; do
    if out=$(one "$name" "" 2>&1); then echo "$out"; continue; fi
    # the row under the picture may be commentary: it must be one the server
    # sent
    found=
    for talk in "$OUT"/tap/talk-*.txt; do
        [ -f "$talk" ] || continue
        if said=$(one "$name" "${talk##*/}" 2>&1); then echo "$said"; echo "(the commentary: $(cat "$talk"))"; found=1; break; fi
    done
    [ -n "$found" ] || { echo "$out"; fail=1; }
done
exit $fail
