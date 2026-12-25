#!/usr/bin/env bash
# gates.sh [OUT] -- the Channel F client's screens held to the server's
# model of them (internal/chf), in MAME with no server: every built-in
# hole's scene through the client's decoder, then the golfer, the ball, the
# aim mark and the gauge at random on two dozen of them. Three builds: the
# usual clocks after a video strobe (94), a PAL console's on a PAL console
# (105), and as many as the BIOS leaves (136). 0 wrong and 0 early is the
# gate. Needs what src/channelf/build.sh needs, and MAME.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
OUT="${1:-$ROOT/build/chf-gates}"
mkdir -p "$OUT/scenes" "$OUT/things"
OUT="$(cd "$OUT" && pwd)"
( cd "$ROOT/server" && go run ./cmd/chfgen -scenes "$OUT/scenes" && go run ./cmd/chfgen -things "$OUT/things" )
printf 'test 1\nwait 5\nscenes %s\nvcheck\n' "$OUT/scenes" > "$OUT/scenes.txt"
fails=0
for settle in mule pal bios; do
    img="$OUT/$settle"
    if ! TEST=1 SETTLE=$settle OUT="$img/obj" R2R="$img" "$ROOT/src/channelf/build.sh" > "$OUT/$settle.build.log" 2>&1; then
        echo "gates.sh: $settle did not build ($OUT/$settle.build.log)" >&2
        exit 1
    fi
    console=()
    if [ "$settle" = pal ]; then console=(CHFSIM_MACHINE=sabavdpl CHFSIM_CLOCK=2000000); fi
    for kind in scenes things; do
        scen="$OUT/scenes.txt"
        if [ "$kind" = things ]; then scen="$OUT/things/things.txt"; fi
        log="$OUT/$settle-$kind.log"
        env "${console[@]}" CHFSIM_SECONDS="${CHFSIM_SECONDS:-2400}" python3 "$ROOT/tools/chfsim/chfsim.py" \
            "$scen" "$OUT/$settle-$kind" "$img/golf.bin" "$img/obj/golf.lst" > "$log" 2>&1 || true
        same="$(grep "^SAME in all" "$log" || echo "no result ($log)")"
        early="$(grep "^SETTLE" "$log" || echo "no settle count ($log)")"
        echo "$settle $kind: $same; $early"
        case "$same" in *", 0 wrong") ;; *) fails=$((fails + 1)) ;; esac
        case "$early" in "SETTLE 0 early"*) ;; *) fails=$((fails + 1)) ;; esac
    done
done
if [ "$fails" -ne 0 ]; then echo "gates.sh: $fails wrong"; exit 1; fi
echo "gates.sh: every screen is the server's, at all three"
