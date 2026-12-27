#!/usr/bin/env bash
# gates.sh [NAME...] -- the Arcadia live, a scenario of tools/arcsim/scenes
# each, side by side (tools/arcrig/rig.sh, a folder of its own under build/),
# and every screen recorded on the way held to the server's model
# (server/cmd/arccheck). `make arcadia-rig` first. With no names, all of
# them, six at a time. Pictures and logs: build/arc-out/NAME.
#
# play clock full solo (a whole round, as fast as it goes) hand (the map, the
# card, the view turned, leaving asked) late spectate guest reset leave nolobby noseat nosrv
# config; the link: drop cut garble stall; on FujiNet Go Arcadia Desktop's
# core (tools/arcgo/build.sh): goplay gohand gocut goconfig, and gopal at 50 Hz
set -u
cd "$(dirname "$0")/../.."
HERE=$PWD OUT=$PWD/build/arc-out
mkdir -p "$OUT"
( cd server && go build -o ../build/arccheck ./cmd/arccheck && go build -o ../build/golfbot ./cmd/golfbot ) || exit 1
proxy() { echo "python3 $HERE/tools/rigs/$1proxy.py 9915 9914 ${2:-}"; }
bots() { echo "for i in $(seq -s ' ' "$1"); do $HERE/build/golfbot $2 127.0.0.1:9914 dev1 BOT\$i & done; wait"; }

run() { # NAME SCENE [VAR=value...]
    local name=$1 scene=$2 out=$OUT/$1
    shift 2
    env DEVSET=holes=3,bots=1,clock=0 "$@" RIG="$HERE/build/rig-arc-$name" timeout 170 \
        bash tools/arcrig/rig.sh "tools/arcsim/scenes/$scene.txt" "$out" > "$out.log" 2>&1
    {
        echo "== $name"
        grep -E "timeout|PEEK" "$out.log"
        grep -q "^DONE\|^RESET" "$out.log" || { echo "did not finish"; }
        if [ -f "$out/play.rec" ]; then
            build/arccheck build/arcadia-rig/obj "$out/tap" "$out/play.rec" | grep -v "^  " || true
        fi
    } > "$out.res" 2>&1
}
one() {
    case $1 in
    play) run play auto ;;
    clock) run clock auto DEVSET=holes=3,bots=1,clock=1 ;;
    full) run full auto DEVSET=holes=3,bots=0,clock=0 EXTRA="$(bots 7 "-wait 6 -slow 800")" ;;
    solo) run solo round DEVSET=holes=3,bots=0,clock=0 THROTTLE= ;;
    hand) run hand hand ;;
    late) run late late EXTRA="$HERE/build/golfbot -slow 1500 127.0.0.1:9914 dev1 BOB" ;;
    # in to watch, sit down in the middle of a round, watch again
    spectate) run spectate spectate EXTRA="$HERE/build/golfbot -wait 8 -slow 1500 127.0.0.1:9914 dev1 BOB" ;;
    # the waiting room as a guest and as a watcher, another one watching
    guest) run guest guest EXTRA="$(bots 1 "-wait 60")" ;;
    reset) run reset reset ARCSIM_SECONDS=45 ;;
    leave) run leave leave ;;
    nolobby) run nolobby nolobby NAME= ROOM= ;;
    noseat) run noseat noroom DEVSET=holes=3,bots=0,clock=0 EXTRA="$(bots 8 "-wait 60")" ;;
    nosrv) run nosrv noroom VIA=9917 ;;
    config) run config config CONFIG=1 ;;
    drop) run drop auto VIA=9915 EXTRA="$(proxy drop)" ;;
    cut) run cut auto VIA=9915 EXTRA="$(proxy cut "12 connect")" ;;
    garble) run garble auto VIA=9915 EXTRA="$(proxy garble 20)" ;;
    stall) run stall auto VIA=9915 EXTRA="$(proxy stall "shot1 8")" ;;
    goplay) run goplay auto ARCSIM_GO=1 ;;
    gopal) run gopal auto ARCSIM_GO=pal ;;
    gohand) run gohand hand ARCSIM_GO=1 ;;
    gocut) run gocut auto ARCSIM_GO=1 VIA=9915 EXTRA="$(proxy cut "12 connect")" ;;
    goconfig) run goconfig config ARCSIM_GO=1 CONFIG=1 ;;
    *) echo "gates.sh: no scenario $1"; return ;;
    esac
}
[ $# -gt 0 ] || set -- play clock full solo hand late spectate guest reset leave nolobby noseat nosrv config drop cut garble stall \
    goplay gopal gohand gocut goconfig
for name in "$@"; do
    while [ "$(jobs -rp | wc -l)" -ge "${JOBS:-6}" ]; do wait -n; done
    one "$name" &
done
wait
for name in "$@"; do cat "$OUT/$name.res" 2>/dev/null; done
