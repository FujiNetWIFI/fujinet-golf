#!/usr/bin/env bash
# timing.sh [OUT] -- the Astrocade client's rule that no write depends on
# where the beam is: the client built with every interrupt of the play
# screen a scanline early and a scanline late, with a main loop that halts
# and one that does not, and each build held to the server's picture of
# the fixture's scenes (tools/astrosim/refcheck.py: the picture, the
# things on it, the gauge up, and down). Needs what src/astrocade/build.sh
# needs, and MAME.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
OUT="${1:-$ROOT/build/astro-timing}"
mkdir -p "$OUT"
OUT="$(cd "$OUT" && pwd)"
fails=0
for busy in 0 1; do
    for shift in -1 1; do
        tag="b${busy}s${shift}"
        objs="$OUT/$tag/build"
        image="$OUT/$tag/r2r"
        if ! TEST=1 SHIFT=$shift BUSY=$busy OUT="$objs" R2R="$image" "$ROOT/src/astrocade/build.sh" > "$OUT/$tag.build.log" 2>&1; then
            echo "timing.sh: $tag did not build ($OUT/$tag.build.log)" >&2
            exit 1
        fi
        if REFCHECK_BUILD="$objs" REFCHECK_IMAGE="$image/golf.bin" \
            python3 "$ROOT/tools/astrosim/refcheck.py" "$OUT/$tag/runs" > "$OUT/$tag.log" 2>&1; then
            echo "$tag: $(tail -1 "$OUT/$tag.log")"
        else
            echo "$tag: DIFFERS ($OUT/$tag.log)"
            grep -v ": 0 of" "$OUT/$tag.log" | head -8
            fails=$((fails + 1))
        fi
    done
done
if [ "$fails" -ne 0 ]; then
    echo "timing.sh: $fails builds differ"
    exit 1
fi
echo "timing.sh: early or late, halting or not, every run is the server's picture"
