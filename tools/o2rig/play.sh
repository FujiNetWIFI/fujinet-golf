#!/usr/bin/env bash
# play.sh [--live] -- FujiNet Golf on the Odyssey 2 in a FujiNet Go
# Odyssey 2 window (the desktop's GNOME app, on a profile of its own), the
# image on its SD card.
#
# A private golfd here (the one this tree builds: it knows the Odyssey 2),
# its rooms room1-room4 listed: pick one and you're its host, bots fill the
# seats when you start (the button). --live: the live server's rooms instead
# (fujinet.online:9914, the release image's default), once its golfd knows
# the Odyssey 2.
#
# In CONFIG: the button on the SD host, down twice (past the FujiNet folder
# and the header) to GOLF.BIN, the button. The stick is the arrow keys, its
# button the right Ctrl. Left and right aim, up and down pick the club, the
# button starts the swing, takes the power and hits; M the map, S the
# scorecard, CLR (Backspace) back, twice to leave. The name you give is kept
# for next time in build/o2rig/play-local (play-live): delete that folder to
# start over. Close the window to end.
#
#   GO=~/Workspace/fujinet-go-o2-desktop (built in build-gnome); GOLF_PORT=9973
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../.." && pwd)
GO=${GO:-$HOME/Workspace/fujinet-go-o2-desktop}
APP=$GO/build-gnome/frontends/gnome/fujinet-go-o2-gnome
GOLF_PORT=${GOLF_PORT:-9973}
LIVE= HOST=127.0.0.1 PORT=$GOLF_PORT
case ${1:-} in
"") ;;
--live) LIVE=1 HOST=fujinet.online PORT=9914 ;;
-h|--help) sed -n '2,/^set -euo/{/^set -euo/d;s/^# \{0,1\}//;p}' "$0"; exit 0 ;;
*) echo "play.sh: unknown argument $1" >&2; exit 2 ;;
esac
[ -x "$APP" ] || { echo "play.sh: no $APP (build the desktop)" >&2; exit 2; }
OUT=$REPO/build/o2rig/play-$([ -n "$LIVE" ] && echo live || echo local)
SD=$OUT/data/fujinet-go-o2/fujinet/SD
mkdir -p "$OUT/config/fujinet-go-o2" "$SD/FujiNet"
HOST=$HOST PORT=$PORT R2R=$OUT OUT=$OUT/obj bash "$REPO/src/o2/build.sh" > "$OUT/build.log" 2>&1 || { tail "$OUT/build.log" >&2; exit 1; }
cp "$OUT/golf.bin" "$SD/golf.bin"
# the console's own ROMs, if the app you use has them: without its character
# set there are no words (else Import BIOS... in the window, once)
ROMS=${XDG_DATA_HOME:-$HOME/.local/share}/fujinet-go-o2/roms
[ ! -d "$ROMS" ] || { mkdir -p "$OUT/data/fujinet-go-o2/roms"; cp -n "$ROMS"/* "$OUT/data/fujinet-go-o2/roms/" 2>/dev/null || true; }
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
