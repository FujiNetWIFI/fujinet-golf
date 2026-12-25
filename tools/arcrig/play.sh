#!/usr/bin/env bash
# play.sh [--live] -- FujiNet Golf on the Arcadia 2001 in a FujiNet Go
# Arcadia window (the desktop's GNOME app, on a profile of its own), the
# image on its SD card (tools/osirig/play.sh).
#
# A private golfd here (the one this tree builds: it knows the Arcadia), its
# rooms room1-room4 listed: pick one and you're its host, bots fill the seats
# when you start (FIRE). --live: the live server's rooms instead
# (fujinet.online:9914, the release image's default), once its golfd knows
# the Arcadia.
#
# In CONFIG: FIRE on the SD host, down twice (past the FujiNet folder and the
# header) to GOLF.BIN, FIRE. The disc aims and picks the club, FIRE swings, takes the power and
# hits, 1 and 3 turn the view, ENTER the map, 0 the scorecard, CLEAR back,
# twice to leave. The name you give is kept for next time in
# build/arcrig/play-local (play-live): delete that folder to start over.
# Close the window to end.
#
#   ARC=~/Workspace/fujinet-go-arcadia-desktop (built in build-gnome); GOLF_PORT=9972
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../.." && pwd)
ARC=${ARC:-$HOME/Workspace/fujinet-go-arcadia-desktop}
APP=$ARC/build-gnome/frontends/gnome/fujinet-go-arcadia-gnome
GOLF_PORT=${GOLF_PORT:-9972}
LIVE= SRV=127.0.0.1:$GOLF_PORT
case ${1:-} in
"") ;;
--live) LIVE=1 SRV=fujinet.online:9914 ;;
-h|--help) sed -n '2,/^set -euo/{/^set -euo/d;s/^# \{0,1\}//;p}' "$0"; exit 0 ;;
*) echo "play.sh: unknown argument $1" >&2; exit 2 ;;
esac
[ -x "$APP" ] || { echo "play.sh: no $APP (build the desktop)" >&2; exit 2; }
OUT=$REPO/build/arcrig/play-$([ -n "$LIVE" ] && echo live || echo local)
SD=$OUT/data/fujinet-go-arcadia/fujinet/SD
mkdir -p "$OUT/config/fujinet-go-arcadia" "$SD/FujiNet"
R2R=$OUT DEFSRV=$SRV OUT=$OUT/obj "$REPO/src/arcadia/build.sh" > "$OUT/build.log" 2>&1 || { tail "$OUT/build.log" >&2; exit 1; }
cp "$OUT/golf.bin" "$SD/golf.bin"
pids=()
cleanup() {
    for pid in "${pids[@]}"; do kill "$pid" 2>/dev/null && wait "$pid" 2>/dev/null || true; done
}
trap cleanup EXIT
if [ -z "$LIVE" ]; then
    if ss -ltn | grep -q ":$GOLF_PORT "; then echo "play.sh: port $GOLF_PORT is taken" >&2; exit 1; fi
    # the lobby's room appkey (creator 1, app 1, key 14h): this server, no table (its list)
    printf 'tcp://127.0.0.1:%s/' "$GOLF_PORT" > "$SD/FujiNet/00010114.key"
    ( cd "$REPO/server" && go build -o "$OUT/golfd" ./cmd/golfd )
    # (never registered with the lobby)
    env -u GOLF_LOBBY "$OUT/golfd" -stream "127.0.0.1:$GOLF_PORT" > "$OUT/server.log" 2>&1 &
    pids+=($!)
    for _wait in $(seq 40); do ss -ltn | grep -q ":$GOLF_PORT " && break; sleep 0.25; done
    ss -ltn | grep -q ":$GOLF_PORT " || { echo "play.sh: no server on $GOLF_PORT (see $OUT/server.log)" >&2; exit 1; }
fi
XDG_CONFIG_HOME=$OUT/config XDG_DATA_HOME=$OUT/data "$APP"
