#!/usr/bin/env bash
# views.sh [NAME...] -- the Odyssey 2's picture held to the server's model,
# half dot for half dot, in MAME on both consoles: cmd/o2live stands in for
# golfd and sends the client every view of the built-in courses (all), 200
# made-up scenes at the chip's limits (hard) and 27 shots, each filmed frame by
# frame (shots); ...pal: on a Videopac. With no names, all six, a console's
# three one after another, the two consoles side by side: some nine minutes,
# and the shots must not be starved. Pictures: build/o2-out/views-NAME.
set -u
cd "$(dirname "$0")/../.."
OUT=$PWD/build/o2-out
mkdir -p "$OUT"
make -s o2-rig > "$OUT/build.log" 2>&1 || { tail -20 "$OUT/build.log"; exit 1; }
( cd server && go build -o ../build/o2live ./cmd/o2live ) || exit 1
one() { # NAME
    local name=$1 out=$OUT/views-$1 as=o2 args
    [ "${name%pal}" = "$name" ] || { as=o2pal; export O2SIM_MACHINE=videopac; }
    case ${name%pal} in
    all) args="-every 1" ;;
    hard) args="-hard 200" ;;
    shots) args="-every 5 -shots" ;;
    *) echo "views.sh: no $name"; return 2 ;;
    esac
    rm -rf "$out"
    FEED="$args -as $as" O2SIM_SECONDS=420 RIG="$PWD/build/rig-o2-$as" \
        timeout 520 tools/o2rig/rig.sh "$out.scn" "$out" > "$out.log" 2>&1
    echo "== $name"
    build/o2live -check -as "$as" -tap "$out/tap" -sim "$out.log" -shots-in "$out" -lst build/o2-rig/golf_p4.lst
}
some() { local bad=0; for name in "$@"; do one "$name" || bad=1; done; return $bad; }
main() {
    [ $# -gt 0 ] || set -- all hard shots allpal hardpal shotspal
    local ntsc=() pal=() bad=0
    for name in "$@"; do if [ "${name%pal}" = "$name" ]; then ntsc+=("$name"); else pal+=("$name"); fi; done
    ( some "${ntsc[@]}" ) > "$OUT/views.res" 2>&1 & local one=$!
    ( some "${pal[@]}" ) > "$OUT/viewspal.res" 2>&1 & local two=$!
    wait $one || bad=1
    wait $two || bad=1
    cat "$OUT/views.res" "$OUT/viewspal.res"
    return $bad
}
main "$@"; exit # (read whole before it runs: it may be edited meanwhile)
