#!/usr/bin/env bash
# rig.sh -- the Odyssey 2 client live: a private golfd, a fujinet-pc (the
# RS232 build) on BoIP, and MAME's Odyssey 2 with the FujiNet cart
# (-cartslot fujinet) driven by tools/o2sim/o2sim.py, all in a namespace of
# their own (unshare -rnm: no network but its own, and no gamepads: a pad on
# the desk would play a seat).
#
#   tools/o2rig/rig.sh SCENARIO OUTDIR
#
# Uses build/o2-rig/golf.bin (BUILD=1 builds it first: its server is the
# rig's, 127.0.0.1:9914; ROM= another image, its listings in LSTDIR, default
# beside it). AUTO=1: the shots are played for us (hole.inc TESTHK, poked
# into the image). Builds golfd into RIG and starts it on 9914 with DEVSET
# (golfd -devset; default holes=3,bots=1,clock=0: the dev rooms' bots fill
# the room when the host starts). FEED="args": cmd/o2live stands in for
# golfd: `-feed :9914` and these; what it sends is in OUTDIR/tap, and SCENARIO is
# written by it (KEEP=1: is ours). TAP=1:
# cmd/vcstap between the FujiNet and golfd, its documents in OUTDIR/tap. A
# copy of fujinet-pc-rs232's dist (FNPC; never the live one) with the
# lobby's appkeys seeded: name NAME (ODY), server
# tcp://127.0.0.1:9914/?table=TABLE (default dev1; ROOM= overrides, ROOM=
# empty: none). EXTRA: a command run in the namespace first, VIA=port: the
# room is there (tools/rigs: a proxy that drops bytes). CONFIG=1: the cart
# boots CONFIG instead (CONFIGBIN, fujinet-config's o2 build), ours on the SD
# card as golf.bin. DEBUG=1: golfd logs its frames. ALIAS=name: the private
# golfd answers to that name too inside the namespace (the image that ships
# asks fujinet.online: run it here first).
# O2SIM_* pass through (O2SIM_MACHINE=videopac: PAL). MAME runs throttled:
# the cart's transactions take real time, as on a console. Never the
# production server or the lobby.
set -euo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
OUT=$(realpath -m "$2")
RIG=$(realpath -m "${RIG:-$HERE/build/rig-o2}")
FNPC=${FNPC:-$HOME/Workspace/fujinet-pc-rs232/build/dist}
NAME=${NAME-ODY}
TABLE=${TABLE:-dev1}
PORT=9914
[ "${TAP:-0}" = 1 ] && PORT=9916
ROOM=${ROOM-tcp://127.0.0.1:${VIA:-$PORT}/?table=$TABLE}
DEVSET=${DEVSET-holes=3,bots=1,clock=0}
BOIP=9995
ROM=$(realpath -m "${ROM:-$HERE/build/o2-rig/golf.bin}")
LSTDIR=$(realpath -m "${LSTDIR:-$(dirname "$ROM")}")
mkdir -p "$RIG" "$OUT/tap"

if [ "${BUILD:-0}" = 1 ]; then
    HOST=127.0.0.1 PORT=9914 RIG=1 OUT="$HERE/build/o2-rig" R2R="$HERE/build/o2-rig" \
        bash "$HERE/src/o2/build.sh" > "$RIG/build.log" 2>&1 || { tail -20 "$RIG/build.log"; exit 1; }
fi
( cd "$HERE/server" && go build -o "$RIG/golfd" ./cmd/golfd && go build -o "$RIG/o2live" ./cmd/o2live && go build -o "$RIG/vcstap" ./cmd/vcstap )
cp "$ROM" "$RIG/golf.bin"
if [ "${AUTO:-0}" != 0 ]; then
    # TESTHK is page 4's first byte at $E00
    printf "\\x0$AUTO" | dd of="$RIG/golf.bin" bs=1 seek=$((1024 + 4 * 2048 + 0x600)) conv=notrunc status=none
fi
SCEN=$(realpath -m "$1")
if [ -n "${FEED:-}" ] && [ "${KEEP:-0}" = 0 ]; then
    ( cd "$HERE/server" && "$RIG/o2live" $FEED -scenario "$SCEN" )
    # (the room asks: PLAY or WATCH; FIRE takes PLAY)
    sed -i "1i until TXTM 5 900\nwait 30\npress fire" "$SCEN"
fi

# FujiNet: the binary and its data, a fresh SD with the appkeys, the config
# without the cloud sections, CONFIG off, BoIP on our port
rm -rf "${RIG:?}/fn"; mkdir -p "$RIG/fn/SD/FujiNet"
cp "$FNPC/fujinet" "$RIG/fn/"
cp -a "$FNPC/data" "$RIG/fn/"
python3 - "$FNPC/fnconfig.ini" "$RIG/fn/fnconfig.ini" "$BOIP" <<'PY'
import re, sys
out, sec = [], ""
for line in open(sys.argv[1]).read().replace("\r", "").splitlines():
    m = re.match(r"\[(.*)\]", line)
    if m:
        sec = m.group(1)
    if sec in ("GoogleDrive", "S3", "OneDrive") or re.match(r"(Host|Mount)\d", sec):
        continue
    if sec == "General" and line.startswith("configenabled="):
        line = "configenabled=0"
    if sec == "BOIP" and line.startswith("host="):
        line = "host=127.0.0.1"
    if sec == "BOIP" and line.startswith("port="):
        line = "port=" + sys.argv[3]
    if sec == "BOIP" and line.startswith("enabled="):
        line = "enabled=1"
    out.append(line)
open(sys.argv[2], "w").write("\n".join(out) + "\n")
PY
CART=$RIG/golf.bin
if [ "${CONFIG:-0}" = 1 ]; then
    printf '\n[Host1]\ntype=SD\nname=SD\n' >> "$RIG/fn/fnconfig.ini"
    cp "$RIG/golf.bin" "$RIG/fn/SD/golf.bin"
    CART=$(realpath "${CONFIGBIN:-$HOME/Workspace/fujinet-config/o2/build/config.bin}")
fi
[ -n "$NAME" ] && printf '%s' "$NAME" > "$RIG/fn/SD/FujiNet/00010100.key"
[ -n "$ROOM" ] && printf '%s' "$ROOM" > "$RIG/fn/SD/FujiNet/00010114.key"

export CART RIG OUT DEVSET EXTRA BOIP HERE SCEN DEBUG FEED="${FEED:-}" TAP="${TAP:-0}" ALIAS="${ALIAS:-}"
export O2SIM_LST="$LSTDIR/golf_p4.lst"
exec unshare -rnm bash -c '
    ip link set lo up
    if [ -n "${ALIAS:-}" ]; then
        printf "127.0.0.1 localhost %s\n" "$ALIAS" > "$RIG/hosts"
        printf "hosts: files\n" > "$RIG/nsswitch.conf"
        mount --bind "$RIG/hosts" /etc/hosts
        mount --bind "$RIG/nsswitch.conf" /etc/nsswitch.conf
    fi
    # no gamepads: a pad on the desk would play (SDL opens /dev/input and hidraw)
    mount -t tmpfs tmpfs /dev/input 2>/dev/null || true
    for h in /dev/hidraw*; do [ -e "$h" ] && mount --bind /dev/null "$h" 2>/dev/null || true; done
    if [ -n "$FEED" ]; then
        ( cd "$HERE/server" && exec "$RIG/o2live" -feed :9914 -tap "$OUT/tap" $FEED > "$OUT/server.log" 2>&1 ) &
    else
        GOLF_STREAM_DEBUG=${DEBUG:-} "$RIG/golfd" -stream :9914 -seed 7 -devset "$DEVSET" > "$OUT/server.log" 2>&1 &
    fi
    srv=$!
    ( cd "$RIG/fn" && exec ./fujinet -u http://127.0.0.1:8001 > "$RIG/fujinet.log" 2>&1 ) &
    fn=$!
    more=
    trap "kill -9 $srv $fn \$more 2>/dev/null; true" EXIT
    if [ "$TAP" = 1 ]; then "$RIG/vcstap" -out "$OUT/tap" & more="$more $!"; fi
    for i in $(seq 40); do ss -ltn | grep -q ":9914 " && ss -ltn | grep -q ":$BOIP " && break; sleep 0.25; done
    if [ -n "${EXTRA:-}" ]; then bash -c "$EXTRA" > "$RIG/extra.log" 2>&1 & more="$more $!"; fi
    O2SIM_FUJINET=127.0.0.1:$BOIP python3 "$HERE/tools/o2sim/o2sim.py" "$SCEN" "$OUT" "$CART"
'
