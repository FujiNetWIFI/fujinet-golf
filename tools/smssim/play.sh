#!/usr/bin/env bash
# play.sh [--live] -- FujiNet Golf on the Master System in a FujiNet Go SMS window (the
# desktop's GNOME app, on a profile of its own), the cartridge image booted
# straight away.
#
#   tools/smssim/play.sh
#
# A private golfd here (the one this tree builds: it knows the Master System), its
# rooms listed: pick one and you're its host, bots fill the seats when you
# start. --live: the live server's rooms instead (r2r/sms/golf.sms built
# with SERVER=fujinet.online:9914), once its golfd knows the Master System.
#
# The pad, as the app's keys: the cursor keys, Z is button 1, X
# is button 2, RETURN is Pause; a gamepad works too. The name you give is
# kept for next time in build/sms-play/local (live): delete that folder to
# start over. Close the window to end.
#
#   APP=/usr/local/bin/fujinet-go-sms-gnome; GOLF_PORT=9973
set -euo pipefail
REPO=$(cd "$(dirname "$0")/../.." && pwd)
APP=${APP:-$(command -v fujinet-go-sms-gnome || true)}
GOLF_PORT=${GOLF_PORT:-9973}
KIND=local
case "${1:-}" in
"") ;;
--live) KIND=live ;;
-h|--help) sed -n '2,/^set -euo/{/^set -euo/d;s/^# \{0,1\}//;p}' "$0"; exit 0 ;;
*) echo "play.sh: unknown argument $1" >&2; exit 2 ;;
esac
[ -x "$APP" ] || { echo "play.sh: no fujinet-go-sms-gnome (APP=)" >&2; exit 2; }
ROM=$REPO/r2r/sms/golf.sms
[ -f "$ROM" ] || make -C "$REPO" sms
OUT=$REPO/build/sms-play/$KIND
SD=$OUT/data/fujinet-go-sms/fujinet/SD
mkdir -p "$OUT/config/fujinet-go-sms" "$SD/FujiNet"
INI=$OUT/config/fujinet-go-sms/settings.ini
touch "$INI"
sed -i '/^cart=/d' "$INI"
printf 'cart=%s\n' "$ROM" >> "$INI"
srv=
trap '[ -z "$srv" ] || kill "$srv" 2>/dev/null || true' EXIT
if [ "$KIND" = local ]; then
    if ss -ltn | grep -q ":$GOLF_PORT "; then echo "play.sh: port $GOLF_PORT is taken" >&2; exit 1; fi
    # the lobby's room appkey (creator 1, app 1, key 14h): this server, no table (its list)
    printf 'tcp://127.0.0.1:%s/' "$GOLF_PORT" > "$SD/FujiNet/00010114.key"
    ( cd "$REPO/server" && go build -o "$OUT/golfd" ./cmd/golfd )
    # (never registered with the lobby)
    env -u GOLF_LOBBY "$OUT/golfd" -stream "127.0.0.1:$GOLF_PORT" > "$OUT/server.log" 2>&1 &
    srv=$!
    for _wait in $(seq 40); do ss -ltn | grep -q ":$GOLF_PORT " && break; sleep 0.25; done
fi
XDG_CONFIG_HOME=$OUT/config XDG_DATA_HOME=$OUT/data "$APP"
