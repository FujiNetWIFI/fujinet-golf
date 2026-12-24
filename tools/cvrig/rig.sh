#!/usr/bin/env bash
# rig.sh -- the ColecoVision client live: a private golfd, a fujinet-pc (the
# FujiBus build, its BoIP listener) and the stock console with the FujiNet
# cartridge (tools/tmssim/tmsrun cvnet: adamcore, the firmware's own mailbox
# code, the VDP timing guard), all in a network namespace of their own
# (unshare -rn), so nothing reaches the real server.
#
#   tools/cvrig/rig.sh SCENARIO OUTDIR
#
# Uses r2r/coleco/golf.col and build/coleco/golf.map as built (IMAGE=, MAP=
# for others). Starts golfd on 9914 with DEVSET (golfd -devset; default
# holes=3,bots=1,clock=0), the fujinet-pc with the lobby's appkeys seeded:
# name NAME (default COL), server tcp://127.0.0.1:9914/?table=TABLE (default
# dev1; ROOM= overrides, ROOM= empty: none, so the title and the room list).
# Then SCENARIO is run in real time (tmsrun's language); the pictures come
# out as PNGs. CARTLAG=N: the cartridge answers N frames late (cvcart.c).
# CONFIG=1: the cartridge serves CONFIG (CONFIGBIN), which boots our image
# from the fujinet-pc's SD. EXTRA: a command run in the namespace first (a
# proxy in front of the server). ALIAS=name: the private golfd answers to
# that host name too (an image built with SERVER=name:9914).
# EMU=mame: MAME's coleco with its FujiNet cartridge instead (the same
# mailbox code in another console; MACHINE=colecop is the 50 Hz one), driven
# by tools/coleco/colsim.py: its own scenario language (tools/cvrig/mame/).
# The copied fujinet-pc config loses its cloud sections (they hold tokens).
set -euo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
SCEN=$(realpath "$1")
OUT=$(realpath -m "$2")
RIG=$(realpath -m "${RIG:-$HERE/build/rig-cv}")
NAME=${NAME-COL}
TABLE=${TABLE:-dev1}
ROOM=${ROOM-tcp://127.0.0.1:9914/?table=$TABLE}
DEVSET=${DEVSET-holes=3,bots=1,clock=0}
IMAGE=$(realpath "${IMAGE:-$HERE/r2r/coleco/golf.col}")
MAP=$(realpath "${MAP:-$HERE/build/coleco/golf.map}")
FNPC_DIST=${FNPC_DIST:-$HOME/Workspace/fujinet-pc-rs232/build/dist}
BOIP=9995
mkdir -p "$RIG" "$OUT"
( cd "$HERE/server" && go build -o "$RIG/golfd" ./cmd/golfd )
make -s -C "$HERE/tools/tmssim" > /dev/null

rm -rf "$RIG/fn"; mkdir -p "$RIG/fn/SD/FujiNet"
cp -a "$FNPC_DIST/fujinet" "$FNPC_DIST/data" "$RIG/fn/"
python3 - "$FNPC_DIST/fnconfig.ini" "$RIG/fn/fnconfig.ini" "$BOIP" <<'PY'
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
CART=$IMAGE
if [ "${CONFIG:-0}" = 1 ]; then
    printf '\n[Host1]\ntype=SD\nname=SD\n' >> "$RIG/fn/fnconfig.ini"
    cp "$IMAGE" "$RIG/fn/SD/golf.col"
    CART=$(realpath "${CONFIGBIN:-$HOME/Workspace/fujinet-config/coleco/build/config.bin}")
fi
[ -n "$NAME" ] && printf '%s' "$NAME" > "$RIG/fn/SD/FujiNet/00010100.key"
[ -n "$ROOM" ] && printf '%s' "$ROOM" > "$RIG/fn/SD/FujiNet/00010114.key"

EMU=${EMU:-}
export RIG OUT HERE SCEN MAP DEVSET EXTRA ALIAS CART BOIP EMU
export COLSIM_MACHINE=${MACHINE:-coleco}
[ "${CONFIG:-0}" = 1 ] && [ "$EMU" = mame ] && export COLSIM_CART=$CART
export TMSRUN_CARTLAG=${CARTLAG:-} TMSRUN_CARTLOG=${CARTLOG:-}
[ -n "$TMSRUN_CARTLAG" ] || unset TMSRUN_CARTLAG
[ -n "$TMSRUN_CARTLOG" ] || unset TMSRUN_CARTLOG
[ "$EMU" = mame ] && MNT=-m || MNT=${ALIAS:+-m}
unshare -rn $MNT bash -c '
    ip link set lo up
    if [ "$EMU" = mame ]; then      # no gamepads: a pad on the desk would play (SDL opens them)
        mount -t tmpfs tmpfs /dev/input 2>/dev/null || true
        for h in /dev/hidraw*; do [ -e "$h" ] && mount --bind /dev/null "$h" 2>/dev/null || true; done
    fi
    if [ -n "${ALIAS:-}" ]; then
        printf "127.0.0.1 localhost %s\n" "$ALIAS" > "$RIG/hosts"
        printf "hosts: files\n" > "$RIG/nsswitch.conf"
        mount --bind "$RIG/hosts" /etc/hosts
        mount --bind "$RIG/nsswitch.conf" /etc/nsswitch.conf
    fi
    GOLF_STREAM_DEBUG=${DEBUG:-} "$RIG/golfd" -stream :9914 -seed 7 -devset "$DEVSET" > "$OUT/server.log" 2>&1 &
    pids=$!
    ( cd "$RIG/fn" && exec ./fujinet -u http://127.0.0.1:8032 ) > "$OUT/fn.log" 2>&1 &
    pids="$pids $!"
    trap "kill \$pids 2>/dev/null; true" EXIT
    for i in $(seq 60); do ss -ltn | grep -q ":9914 " && ss -ltn | grep -q ":$BOIP " && break; sleep 0.25; done
    if [ -n "${EXTRA:-}" ]; then bash -c "$EXTRA" > "$OUT/extra.log" 2>&1 & pids="$pids $!"; fi
    if [ "$EMU" = mame ]; then
        COLSIM_FUJINET=127.0.0.1:$BOIP python3 "$HERE/tools/coleco/colsim.py" "$SCEN" "$OUT" "$CART" "$MAP" > "$OUT/colsim.log" 2>&1
        echo "colsim exit $?"
        tail -40 "$OUT/colsim.log"
    else
        FUJINET_TCP=127.0.0.1:$BOIP "$HERE/tools/tmssim/tmsrun" cvnet "$CART" "$MAP" "$SCEN" "$OUT" > "$OUT/tmsrun.log" 2>&1
        echo "tmsrun exit $?"
        tail -40 "$OUT/tmsrun.log"
    fi
'
python3 - "$OUT" <<'PY'
import glob, os, sys
from PIL import Image
for f in glob.glob(os.path.join(sys.argv[1], "*.ppm")):
    im = Image.open(f)
    im = im.resize((int(im.size[0] * 2 * 73 / 64), im.size[1] * 2), Image.NEAREST)
    im.save(f[:-4] + ".png")
    os.remove(f)
PY
