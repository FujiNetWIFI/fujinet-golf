#!/usr/bin/env bash
# play.sh [24|48] [color] [--live] -- FujiNet Golf on the Challenger 1P in a
# FujiNet Go OSI window (the desktop's GNOME app, on a profile of its own),
# the disk on its SD card (FujiBarrage's tools/osirig/play.sh).
#
#   tools/osirig/play.sh            the 24x24 program, black and white
#   tools/osirig/play.sh 48 color   the 48x12 program with the 630's colour and tone
#
# A private golfd here (the one this tree builds: it knows the C1P), its
# rooms room1-room4 listed: pick one and you're its host, bots fill the seats
# when you start (SPACE). --live: the live server's rooms instead
# (fujinet.online:9914, the release disk's default), once its golfd knows
# the C1P.
#
# In CONFIG: RETURN on the SD host, D twice (past the FujiNet folder and the
# header) to GOLF.65D, RETURN, RETURN (read only), then ESC twice to boot it.
# Keys: O / P aim, Q / A the club (or joystick 1), SPACE swings, takes the
# power and hits, M the map, S the scorecard, ESC leaves.
# The app's keys are positional (held as long as yours are). The name you
# give is kept for next time, with CONFIG's, in build/osirig/play-local
# (play-live): delete that folder to start over. Close the window to end.
#
#   OSI=~/Workspace/fujinet-go-osi-desktop (built in build-gnome); GOLF_PORT=9971
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../.." && pwd)
OSI=${OSI:-$HOME/Workspace/fujinet-go-osi-desktop}
APP=$OSI/build-gnome/frontends/gnome/fujinet-go-osi-gnome
GOLF_PORT=${GOLF_PORT:-9971}
PREFS=0 LIVE=
for arg in "$@"; do
    case $arg in
    24) ;;
    48) PREFS=$((PREFS | 1)) ;;
    color|colour) PREFS=$((PREFS | 2)) ;;
    --live) LIVE=1 ;;
    -h|--help) sed -n '2,/^set -euo/{/^set -euo/d;s/^# \{0,1\}//;p}' "$0"; exit 0 ;;
    *) echo "play.sh: unknown argument $arg" >&2; exit 2 ;;
    esac
done
if [ -n "$LIVE" ]; then
    DISK=$REPO/r2r/osic1p/golf.65d
    SRV=fujinet.online:9914
else
    DISK=$REPO/r2r/osic1p/golf-rig.65d
    SRV=127.0.0.1:$GOLF_PORT
fi
if [ ! -f "$DISK" ] || ! grep -aq "$SRV" "$DISK"; then
    SERVER=$SRV "$REPO/tools/osi/build.sh" "$(basename "$DISK" .65d)" | tail -1
fi
[ -x "$APP" ] || { echo "play.sh: no $APP (build the desktop)" >&2; exit 2; }
OUT=$REPO/build/osirig/play-$([ -n "$LIVE" ] && echo live || echo local)
SD=$OUT/data/fujinet-go-osi/fujinet/SD
mkdir -p "$OUT/config/fujinet-go-osi" "$SD/FujiNet"
cp "$DISK" "$SD/golf.65d"
printf 'card_prefs=%d\nkey_mode=1\n' "$PREFS" > "$OUT/config/fujinet-go-osi/settings.ini"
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
