#!/usr/bin/env bash
# gates.sh [NAME...] -- the Odyssey 2 live, a scenario of tools/o2sim/scenes
# each, side by side (tools/o2rig/rig.sh, a folder of its own under build/),
# and every picture recorded on the way, words, sprites and all, held to the
# server's model (cmd/o2live -check -live). With no names, all of them, four
# at a time (JOBS; they run in real time and must not be starved). Pictures
# and logs: build/o2-out/NAME. NAMEpal: on the PAL console; goNAME, goNAMEpal:
# on FujiNet Go Odyssey 2 Desktop's core (tools/o2go/build.sh first).
#
# noisy is there to be survived: its words may be wrong until the next STATE.
#
# round full (seven others) spect (watch, sit, watch) watchcut hand late reset names clock noseat nosrv config;
# the link: drop garble noisy (a byte every 2 s) cut stall
set -u
cd "$(dirname "$0")/../.."
HERE=$PWD OUT=$PWD/build/o2-out
mkdir -p "$OUT"
( cd server && go build -o ../build/o2live ./cmd/o2live && go build -o ../build/golfbot ./cmd/golfbot ) || exit 1
make -s o2-rig > "$OUT/build.log" 2>&1 || { tail -20 "$OUT/build.log"; exit 1; }
proxy() { echo "python3 $HERE/tools/rigs/$1proxy.py 9915 9916 ${2:-}"; }
bots() { echo "for i in $(seq -s ' ' "$1"); do $HERE/build/golfbot $2 127.0.0.1:9914 dev1 BOT\$i & done; wait"; }

run() { # NAME SCENE [VAR=value...]
    local name=$1 scene=$2 out=$OUT/$1 as=o2
    shift 2
    [ -z "$GO" ] || set -- O2SIM_GO=1 "$@"
    [ -z "$PAL" ] || { as=o2pal; set -- O2SIM_MACHINE=videopac "$@"; }
    rm -rf "$out"
    env DEVSET=holes=3,bots=1,clock=0 TAP=1 O2SIM_SECONDS=900 "$@" RIG="$HERE/build/rig-o2-$name" \
        timeout 1000 bash tools/o2rig/rig.sh "tools/o2sim/scenes/$scene.txt" "$out" > "$out.log" 2>&1
    {
        echo "== $name"
        grep -E "ERROR|out of frames|PEEK" "$out.log"
        [ -f "$out/last.png" ] || echo "did not finish"
        grep -c "resync" "$out/server.log" | sed 's/$/ resyncs/'
        build/o2live -check -live -as "$as" -v -tap "$out/tap" -sim "$out.log" -shots-in "$out" -lst build/o2-rig/golf_p4.lst
    } > "$out.res" 2>&1
}
one() {
    local name=$1 PAL= GO= base=${1#go}
    [ "$base" = "$name" ] || GO=1
    [ "${name%pal}" = "$name" ] || PAL=1
    case ${base%pal} in
    round) run "$name" round AUTO=1 DEVSET=holes=3,bots=3,clock=0 ;;
    full) run "$name" play AUTO=1 DEVSET=holes=3,bots=0,clock=0 EXTRA="$(bots 7 "-wait 12 -slow 800")" ;;
    hand) run "$name" hand ;;
    late) run "$name" late EXTRA="$HERE/build/golfbot -slow 1500 127.0.0.1:9914 dev1 BOB" ;;
    reset) run "$name" reset ;;
    names) run "$name" names NAME= ROOM= ;;
    clock) run "$name" clock DEVSET=holes=1,bots=1,clock=1 ;;
    noseat) run "$name" noseat DEVSET=holes=3,bots=0,clock=0 EXTRA="$(bots 8 "-wait 60")" ;;
    nosrv) run "$name" noseat VIA=9917 ;;
    config) run "$name" config CONFIG=1 ;;
    drop) run "$name" play AUTO=1 VIA=9915 EXTRA="$(proxy drop)" ;;
    noisy) run "$name" play AUTO=1 VIA=9915 DEVSET=holes=6,bots=2,clock=0 EXTRA="$(proxy garble "15 2")" ;;
    garble) run "$name" play AUTO=1 VIA=9915 EXTRA="$(proxy garble 20)" ;;
    cut) run "$name" play AUTO=1 VIA=9915 EXTRA="$(proxy cut "20 connect")" ;;
    stall) run "$name" play AUTO=1 VIA=9915 EXTRA="$(proxy stall "shot1 8")" ;;
    spect) run "$name" spect AUTO=1 DEVSET=holes=3,bots=0,clock=0 \
        EXTRA="$HERE/build/golfbot -wait 30 -slow 1500 127.0.0.1:9914 dev1 BOB" ;;
    watchcut) run "$name" watchcut VIA=9915 EXTRA="$HERE/build/golfbot -wait 300 127.0.0.1:9914 dev1 BOB & sleep 1; $(proxy cut "20 connect")" ;;
    *) echo "gates.sh: no scenario $name"; return ;;
    esac
}
main() {
    [ $# -gt 0 ] || set -- round full spect watchcut hand late reset names clock noseat nosrv config drop garble noisy cut stall roundpal handpal
    for name in "$@"; do
        while [ "$(jobs -rp | wc -l)" -ge "${JOBS:-4}" ]; do wait -n; done
        one "$name" &
    done
    wait
    for name in "$@"; do cat "$OUT/$name.res" 2>/dev/null; done
}
main "$@"; exit # (read whole before it runs: it may be edited meanwhile)
