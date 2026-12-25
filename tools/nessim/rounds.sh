#!/usr/bin/env bash
# rounds.sh OUTDIR [NAME...] -- whole rounds of three holes in FujiNet Go
# NES's core, side by side: on each region's console, and through each of
# tools/rigs' bad links: the first frame lost, a byte garbled, the link cut,
# held up. Each must end at the last card, with every filmed picture the
# server's (server/cmd/nescheck), nothing written to the picture chip while
# it draws, and a RESYNC only where the link was garbled, cut or held.
set -uo pipefail
cd "$(dirname "$0")/../.."
OUT=$(realpath -m "${1:?OUTDIR}"); shift
mkdir -p "$OUT"
(cd server && go build -o ../build/nescheck ./cmd/nescheck)
far='tcp://127.0.0.1:9924/?table=dev1'
rigs=$PWD/tools/rigs
all=(ntsc pal dendy drop garble cut stall)
[ $# -gt 0 ] && all=("$@")
run() {
    local name=$1; shift
    if env "$@" tools/nessim/rig.sh tools/nessim/scenes/auto.txt "$OUT/$name" > "$OUT/$name.txt" 2>&1; then
        echo PASS >> "$OUT/$name.txt"
    else
        echo FAIL >> "$OUT/$name.txt"
    fi
    build/nescheck -text "$OUT/$name.words" "$OUT/$name/tap" "$OUT/$name/play.film" > "$OUT/$name.check" 2>&1 || echo FAIL >> "$OUT/$name.txt"
}
export ROOM="tcp://127.0.0.1:9916/?table=dev1"
for name in "${all[@]}"; do
    case $name in
    ntsc) run ntsc & ;;
    pal) run pal NESRUN_REGION=pal & ;;
    dendy) run dendy NESRUN_REGION=dendy & ;;
    drop) run drop VIA=9924 EXTRA="python3 $rigs/dropproxy.py 9924 9914" & ;;
    garble) run garble VIA=9924 EXTRA="python3 $rigs/garbleproxy.py 9924 9914 25" & ;;
    cut) run cut VIA=9924 EXTRA="python3 $rigs/cutproxy.py 9924 9914 24 connect" & ;;
    stall) run stall VIA=9924 EXTRA="python3 $rigs/stallproxy.py 9924 9914 15 9" & ;;
    esac
done
wait
bad=0
for name in "${all[@]}"; do
    printf '%-7s%s | %s | %s\n' "$name" "$(tail -n 1 "$OUT/$name.txt")" \
        "$(/usr/bin/grep -hE '_net_resyncs|ran out|ppuguard:.*take' "$OUT/$name/run.log" | tr '\n' ' ')" "$(tail -n 1 "$OUT/$name.check")"
    /usr/bin/grep -q FAIL "$OUT/$name.txt" && bad=1
done
exit $bad
