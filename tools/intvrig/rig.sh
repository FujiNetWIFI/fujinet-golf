#!/usr/bin/env bash
# rig.sh -- the Intellivision client live: a private golfd, a fujinet-pc
# (the RS232 build) on BoIP, and jzIntv (the FujiNet-patched build) driven
# by tools/intvsim/intvsim.py, all in a namespace of their own (unshare
# -rnm: no network but its own, and no gamepads: a pad on the desk would
# play a seat). FujiBarrage's (tools/intvrig/rig.sh), for golfd.
#
#   tools/intvrig/rig.sh SCENARIO OUTDIR
#
# Uses build/intv-rig/golf.rom and its .sym as built (BUILD=1: `make -C
# src/intv rig` first: its default server is the rig's tap, 127.0.0.1:9916;
# ROM= another). Builds golfd into RIG and starts it on 9914 with DEVSET
# (golfd -devset; default holes=3,bots=1,clock=0). A fujinet-pc (FNPC's;
# its config copied without the cloud sections, which hold tokens) in a
# fresh folder of its own under RIG, with the lobby's appkeys seeded: name
# NAME (INTV), server tcp://127.0.0.1:9916/?table=TABLE (default dev1;
# ROOM= overrides, ROOM= empty: none, so the title and the room list).
#
# The client's link goes through a tap (server/cmd/intvtap, on 9916), which
# passes every byte and writes each whole scene the server sends as the
# display it should make, to a fresh folder (TAPDIR): the scenario's
# `watch` holds the console's picture to it after every scene. The tap
# connects to golfd, or to port VIA: a proxy of tools/rigs started by
# EXTRA (a command run in the namespace first), e.g.
#   VIA=9915 EXTRA="python3 tools/rigs/dropproxy.py 9915 9914"
#
# The scenario is intvsim.py's. ECS=1: an ECS attached. PAL=1: a PAL
# console. WINDOW=1: jzIntv's window instead, to play (no scenario). LATE=
# seconds: the console is switched on that long after the rest (for a room
# where EXTRA's golfbot is already playing). ALIAS=name: the private golfd
# answers to that host name too, in the namespace's own /etc/hosts: a ROM
# built for production, with no lobby keys, asks its own default server
# (ROM=r2r/intv/golf.rom ALIAS=fujinet.online NAME= ROOM=; the tap is not
# in its way, so no `watch`). Never the production server or the lobby.
#
# LOBBY=1 (SCENARIO then "-"): the client started as a player starts it,
# from the FujiNet Lobby's ROM, by lobbyboot.py: a private lobby server on
# 127.0.0.1:8096, golfd listing its rooms there with our ROM as the intv
# client (tnfs://SD/fujinet-golf/intv/golf.rom: this FujiNet's SD card),
# the FujiNet with the lobby's name key alone. ROM is then the one that
# ships (r2r/intv/golf.rom). It needs, from outside this repository:
# LOBBYRIG, a folder with `lobbyd` (fujinet-lobby's server, built) and
# `lobby-intv/lobby.rom`, .sym and .lst (fujinet-lobby's intv client built
# for a lobby at 127.0.0.1:8096); LOBBYSQL, the lobby's schema; and, if
# wanted, LOBBYSEED: a saved viewFull whose other games fill its list.
set -euo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
SCEN=$(realpath -m "$1")
OUT=$(realpath -m "$2")
RIG=$(realpath -m "${RIG:-$HERE/build/rig-intv}")
FNPC=${FNPC:-$HOME/Workspace/fujinet-pc-rs232/build/dist}
JZDIR=${JZINTV_DIR:-$HOME/Workspace/jzintv-20200712-src}
NAME=${NAME-INTV}
TABLE=${TABLE:-dev1}
ROOM=${ROOM-tcp://127.0.0.1:9916/?table=$TABLE}
DEVSET=${DEVSET-holes=3,bots=1,clock=0}
VIA=${VIA:-9914}
BOIP=9995
mkdir -p "$RIG" "$OUT"
TAPDIR=$(mktemp -d "$RIG/tap.XXXXXX")

if [ "${BUILD:-0}" = 1 ]; then
    ( cd "$HERE" && make -C src/intv rig > "$RIG/build.log" 2>&1 ) || { tail -20 "$RIG/build.log"; exit 1; }
fi
LOBBY=${LOBBY:-}
LOBBYRIG=${LOBBYRIG:-$HOME/Workspace/fujinet-ads/fujibarrage-intv/rig}
LOBBYSQL=${LOBBYSQL:-$HOME/Workspace/fujinet-lobby/server/lobby_schema.sql}
if [ -n "$LOBBY" ]; then
    ROM=${ROM:-$HERE/r2r/intv/golf.rom}
    ROOM=
    LOBBYDIR=$(mktemp -d "$RIG/lobby.XXXXXX")
fi
ROM=$(realpath "${ROM:-$HERE/build/intv-rig/golf.rom}")
( cd "$HERE/server" && go build -o "$RIG/golfd" ./cmd/golfd && go build -o "$RIG/intvtap" ./cmd/intvtap )

# FujiNet: a fresh folder (its SD with the appkeys, its config without the
# cloud sections, CONFIG off, BoIP on our port); the binary and its data
# stay where they are
FNDIR=$(mktemp -d "$RIG/fn.XXXXXX")
mkdir -p "$FNDIR/SD/FujiNet"
ln -s "$FNPC/data" "$FNDIR/data"
python3 - "$FNPC/fnconfig.ini" "$FNDIR/fnconfig.ini" "$BOIP" <<'PY'
import re, sys
out, section = [], ""
for line in open(sys.argv[1]).read().replace("\r", "").splitlines():
    head = re.match(r"\[(.*)\]", line)
    if head:
        section = head.group(1)
    if section in ("GoogleDrive", "S3", "OneDrive") or re.match(r"(Host|Mount)\d", section):
        continue
    if section == "General" and line.startswith("configenabled="):
        line = "configenabled=0"
    if section == "BOIP" and line.startswith("host="):
        line = "host=127.0.0.1"
    if section == "BOIP" and line.startswith("port="):
        line = "port=" + sys.argv[3]
    if section == "BOIP" and line.startswith("enabled="):
        line = "enabled=1"
    out.append(line)
open(sys.argv[2], "w").write("\n".join(out) + "\n")
PY
[ -n "$NAME" ] && printf '%s' "$NAME" > "$FNDIR/SD/FujiNet/00010100.key"
[ -n "$ROOM" ] && printf '%s' "$ROOM" > "$FNDIR/SD/FujiNet/00010114.key"
if [ -n "$LOBBY" ]; then
    mkdir -p "$FNDIR/SD/fujinet-golf/intv" "$LOBBYDIR/db"
    cp "$ROM" "$FNDIR/SD/fujinet-golf/intv/golf.rom"
    sqlite3 -bail "$LOBBYDIR/db/lobby.sqlite3" < "$LOBBYSQL"
fi

export RIG OUT TABLE DEVSET BOIP HERE SCEN JZDIR ROM FNDIR FNPC TAPDIR VIA LOBBY LOBBYRIG LOBBYDIR=${LOBBYDIR:-}
export EXTRA=${EXTRA:-} WINDOW=${WINDOW:-} LATE=${LATE:-} ALIAS=${ALIAS:-}
exec unshare -rnm bash -c '
    ip link set lo up
    if [ -n "$ALIAS" ]; then
        printf "127.0.0.1 localhost %s\n" "$ALIAS" > "$RIG/hosts"
        printf "hosts: files\n" > "$RIG/nsswitch.conf"
        mount --bind "$RIG/hosts" /etc/hosts
        mount --bind "$RIG/nsswitch.conf" /etc/nsswitch.conf
    fi
    # no gamepads: a pad on the desk would play (SDL opens /dev/input and hidraw)
    mount -t tmpfs tmpfs /dev/input 2>/dev/null || true
    for pad in /dev/hidraw*; do [ -e "$pad" ] && mount --bind /dev/null "$pad" 2>/dev/null || true; done
    lobbyd=
    if [ -n "$LOBBY" ]; then
        ( cd "$LOBBYDIR" && GIN_MODE=release exec "$LOBBYRIG/lobbyd" -srvaddr 127.0.0.1:8096 > "$RIG/lobbyd.log" 2>&1 ) &
        lobbyd=$!
        for try in $(seq 40); do ss -ltn | grep -q ":8096 " && break; sleep 0.25; done
        export GOLF_LOBBY=http://127.0.0.1:8096/server GOLF_REGION=us GOLF_SERVER_URL=tcp://127.0.0.1:9916/
        export GOLF_CLIENT_INTV=tnfs://SD/fujinet-golf/intv/golf.rom
    fi
    GOLF_STREAM_DEBUG=${STREAM_DEBUG:-} "$RIG/golfd" -stream :9914 -devset "$DEVSET" > "$RIG/server.log" 2>&1 &
    server=$!
    ( cd "$FNDIR" && exec "$FNPC/fujinet" -u http://127.0.0.1:8001 > "$RIG/fujinet.log" 2>&1 ) &
    fujinet=$!
    extra=
    tap=
    trap "kill -9 $server $fujinet $lobbyd \$extra \$tap 2>/dev/null; true" EXIT
    for try in $(seq 40); do ss -ltn | grep -q ":9914 " && ss -ltn | grep -q ":$BOIP " && break; sleep 0.25; done
    if [ -n "$EXTRA" ]; then bash -c "$EXTRA" > "$RIG/extra.log" 2>&1 & extra=$!; fi
    for try in $(seq 40); do ss -ltn | grep -q ":$VIA " && break; sleep 0.25; done
    "$RIG/intvtap" -listen 127.0.0.1:9916 -server 127.0.0.1:$VIA -out "$TAPDIR" > "$RIG/tap.log" 2>&1 &
    tap=$!
    for try in $(seq 40); do ss -ltn | grep -q ":9916 " && break; sleep 0.25; done
    if [ -n "$LATE" ]; then sleep "$LATE"; fi
    if [ -n "$WINDOW" ]; then
        SDL_AUDIODRIVER=${SDL_AUDIODRIVER:-pulseaudio} "$JZDIR/bin/linux/jzintv" -z 3 -s0 \
            -e "$JZDIR/rom/exec.bin" -g "$JZDIR/rom/grom.bin" --fujinet=127.0.0.1:$BOIP \
            "$ROM" > "$RIG/jzintv.log" 2>&1 || true
    elif [ -n "$LOBBY" ]; then
        JZINTV_DIR=$JZDIR FUJINET=127.0.0.1:$BOIP python3 -u "$HERE/tools/intvrig/lobbyboot.py" \
            "$LOBBYRIG/lobby-intv" "$ROM" "$OUT"
    else
        JZINTV_DIR=$JZDIR FUJINET=127.0.0.1:$BOIP python3 -u "$HERE/tools/intvsim/intvsim.py" \
            "$ROM" "$SCEN" "$OUT"
    fi
'
