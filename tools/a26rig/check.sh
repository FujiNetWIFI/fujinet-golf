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
for name in "$@"; do
    ( cd "$HERE/server" && "$RIG/vcscheck" -tap "$OUT/tap" -dump "$OUT/$name.mem" -all "$OUT/$name.all" ${PAL:+-pal} ) || fail=1
    if [ -f "$OUT/$name.all" ] && [ -f "$OUT/${name}b.ppm" ]; then
        python3 "$HERE/tools/a26sim/refcheck.py" "$OUT/$name.ppm" "$OUT/$name.all" "$OUT/$name-diff.png" "$OUT/${name}b.ppm" || fail=1
    fi
done
exit $fail
