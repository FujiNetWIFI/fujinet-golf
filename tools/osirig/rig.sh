#!/usr/bin/env bash
# rig.sh STEPS OUTDIR -- FujiNet Golf's Challenger 1P rig (FujiBarrage's
# tools/osirig/rig.sh): a scenario on the C1P disk in the rig's runner
# (tools/osirig/mkprobe.py: FujiNet Go OSI's headless runner, the emulated
# C1P with the FujiNet card and the in-process FujiNet, with steps to hold
# keys and read memory), against a private golfd in a network namespace:
# never the live server, which isn't even reachable from it.
#
# The runner boots CONFIG from the card, which mounts the disk from the SD
# folder; scenarios/boot.inc does that, and STEPS go on from the game's
# start. In STEPS, "shot @/NAME.ppm" writes OUTDIR/NAME.png, "include FILE"
# takes the steps of scenarios/FILE, and @symbol@ is a symbol's address in
# the layout's map.
#
# Env:
#   DISK    the disk (default r2r/osic1p/golf-rig.65d: tools/osi/build.sh
#           golf-rig with SERVER=127.0.0.1:$GOLF_PORT)
#   PREFS   CONFIG's saved screen: 0 24x24 (default), 1 48x12, 2 24x24 in
#           colour, 3 48x12 in colour (the 630 board is always there)
#   DEVSET  golfd -devset: the dev rooms' settings, each a choice's index
#           (clock=1 is the first shot clock; default holes=3,bots=1,clock=0); "none": no server at all
#   SEED    golfd -seed (default 7)
#   NAME    the player's name appkey (default OSI; - for none: the game asks)
#   ROOM    the room appkey: dev1 (default), - for one with no table (the game
#           lists the server's rooms), none for no appkey (the disk's server)
#   PROXY   KIND [ARG]: the room through tools/rigs/<KIND>proxy.py on GOLF_PORT + 1
#   TMO     seconds before the runner is stopped (default 600)
#   LIVE_OK 1: a disk built for the live server all the same (a boot test)
#   GOLF_PORT the private server's port (default 9971)
#   OSI     the desktop's tree (default ~/Workspace/fujinet-go-osi-desktop)
#   EXTRA   a command run in the namespace beside it ($OUT/golfbot is built)
#   AUDIO   1: the sound on (a recstart recording); off by default
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../.." && pwd)
STEPS=$(realpath -m "$1")
OUT=$(realpath -m "$2")
GOLF_PORT=${GOLF_PORT:-9971}
DISK=$(realpath -m "${DISK:-$REPO/r2r/osic1p/golf-rig.65d}")
OSI=${OSI:-$HOME/Workspace/fujinet-go-osi-desktop}
PROBE=$REPO/build/osirig/osiprobe
if ! [ -x "$PROBE" ] || ! [ "$PROBE" -nt "$HERE/mkprobe.py" ]; then
    mkdir -p "$(dirname "$PROBE")"
    python3 -I "$HERE/mkprobe.py" "$OSI" "$PROBE"
fi
[ -f "$DISK" ] && [ -f "$STEPS" ] || { echo "rig.sh: need $DISK and $STEPS" >&2; exit 2; }
if grep -aq "fujinet.online" "$DISK" && [ -z "${LIVE_OK:-}" ]; then
    echo "rig.sh: $DISK plays the live server (SERVER=127.0.0.1:$GOLF_PORT tools/osi/build.sh)" >&2
    exit 2
fi
rm -rf "$OUT"
mkdir -p "$OUT/data/fujinet/SD/FujiNet"
cp "$DISK" "$OUT/golf.65d"
# the lobby's appkeys (creator 1, app 1): the name (key 0), the room (key 14h)
KEYS=$OUT/data/fujinet/SD/FujiNet
NAME=${NAME:-OSI}
ROOM=${ROOM:-dev1}
ROOM_PORT=$GOLF_PORT
[ -z "${PROXY:-}" ] || ROOM_PORT=$((GOLF_PORT + 1))
[ "$NAME" = - ] || printf '%s' "$NAME" > "$KEYS/00010100.key"
if [ "$ROOM" = none ]; then
    :
elif [ "$ROOM" = - ]; then
    printf 'tcp://127.0.0.1:%s/' "$ROOM_PORT" > "$KEYS/00010114.key"
else
    printf 'tcp://127.0.0.1:%s/?table=%s' "$ROOM_PORT" "$ROOM" > "$KEYS/00010114.key"
fi
# the steps: the boot's, then the scenario's
cat "$HERE/scenarios/boot.inc" "$STEPS" |
awk -v dir="$HERE/scenarios" '$1 == "include" {
        while ((getline line < (dir "/" $2)) > 0) print line; next } { print }' |
sed "s|@/|$OUT/|g" > "$OUT/steps.in"
# @symbol@: its address in the program of PREFS's layout (the build's map)
MAP=$REPO/build/osic1p/golf-$(( ${PREFS:-0} % 2 ? 48 : 24 )).map
[ -n "${TEST:-}" ] && MAP=$REPO/build/osic1p-test/golf-$(( ${PREFS:-0} % 2 ? 48 : 24 )).map
python3 -I - "$MAP" "$OUT/steps.in" "$OUT/steps" <<'PY'
import re, sys
syms = {}
for line in open(sys.argv[1]):
    for name, addr in re.findall(r"(\S+)\s+([0-9A-F]{6})\s+[A-Z]+", line):
        syms[name] = addr[2:]
for line in open(sys.argv[1][:-4] + ".lbl"):        # (ld65 -Ln: every label)
    words = line.split()
    if len(words) == 3 and words[0] == "al":
        syms.setdefault(words[2].lstrip("."), words[1][2:])
text = open(sys.argv[2]).read()
def sub(m):
    if m.group(1) not in syms:
        sys.exit("rig.sh: no symbol %s in the map" % m.group(1))
    return "%04X" % (int(syms[m.group(1)], 16) + int(m.group(2) or "0"))
open(sys.argv[3], "w").write(re.sub(r"@([A-Za-z_][A-Za-z0-9_]*)(?:\+(\d+))?@", sub, text))
PY
DEVSET=${DEVSET:-holes=3,bots=1,clock=0}
[ "$DEVSET" = none ] || ( cd "$REPO/server" && go build -o "$OUT/golfd" ./cmd/golfd && go build -o "$OUT/golfbot" ./cmd/golfbot )
FNLIB=$OSI/tools/fujinet/work/out/libfujinet.so
export OUT PROBE FNLIB GOLF_PORT ROOM_PORT DEVSET SEED="${SEED:-7}" TMO="${TMO:-600}" PREFS="${PREFS:-0}"
export EXTRA="${EXTRA:-}" PROXY="${PROXY:-}" PROXIES=$REPO/tools/rigs AUDIO="${AUDIO:-}"
unshare -rn bash -c '
    ip link set lo up
    trap "kill -9 \$(jobs -p) 2>/dev/null; true" EXIT
    if [ "$DEVSET" != none ]; then
        "$OUT/golfd" -stream "127.0.0.1:$GOLF_PORT" -seed "$SEED" -devset "$DEVSET" > "$OUT/server.log" 2>&1 &
        for i in $(seq 40); do ss -ltn | grep -q ":$GOLF_PORT " && break; sleep 0.25; done
        if [ -n "$PROXY" ]; then
            set -- $PROXY
            python3 -I "$PROXIES/${1}proxy.py" "$ROOM_PORT" "$GOLF_PORT" "${@:2}" > "$OUT/proxy.log" 2>&1 &
            for i in $(seq 40); do ss -ltn | grep -q ":$ROOM_PORT " && break; sleep 0.25; done
        fi
    fi
    if [ -n "${EXTRA:-}" ]; then bash -c "$EXTRA" > "$OUT/extra.log" 2>&1 & fi
    SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy timeout -s KILL "$TMO" \
        "$PROBE" --data "$OUT/data" --fujinet-lib "$FNLIB" --set card_prefs="$PREFS" \
        --set enable_gamepad=0 $([ -n "${AUDIO:-}" ] || echo --set enable_audio=0) --import "$OUT/golf.65d" --steps "$OUT/steps" \
        > "$OUT/stdout.txt" 2>&1
    echo "exit $?" >> "$OUT/stdout.txt"
'
for f in "$OUT"/*.ppm; do
    [ -e "$f" ] || continue
    # 384x192 frames, shown 4:3
    magick "$f" -filter point -resize 768x576! "${f%.ppm}.png" && rm -f "$f"
done
grep -E "^(PASS|FAIL|RATE|PEEK)|exit [0-9]" "$OUT/stdout.txt" | tail -n 20
grep -q "^PASS" "$OUT/stdout.txt"    # (the rig's result is the run's)
