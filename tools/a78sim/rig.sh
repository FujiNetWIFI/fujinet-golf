#!/usr/bin/env bash
# rig.sh -- the 7800 client live: a private golfd, a fujinet-pc (the RS232
# build) on BoIP and MAME's 7800 (a78sim.py, in real time), all in a network namespace of their own (unshare -rn), so nothing
# reaches the real server. A78SIM_SYSTEM=a7800p: PAL. FujiBarrage's; the server's side is
# tools/arcrig/rig.sh's.
#
#   tools/a78sim/rig.sh SCENARIO OUTDIR
#
# Uses r2r/atari7800/golf.a78 as built (ROM=, MAP= others). Starts golfd on 9914
# with DEVSET (golfd -devset; default holes=3,bots=1,clock=0: the dev rooms'
# bots fill the room when the host starts); a copy of fujinet-pc-rs232's dist
# (FNPC; never the live one) with the lobby's appkeys: name NAME (A78),
# server tcp://127.0.0.1:9916/?table=TABLE (dev1; ROOM= overrides, ROOM=
# empty: none, so the title and the rooms). The link goes through a tap
# (server/cmd/vcstap on 9916; VIA what it dials, 9914), which writes the
# scenes and the STATEs that pass into OUTDIR/tap. EXTRA: a command run in
# the namespace first (a proxy that drops bytes, other players). DEBUG=1:
# golfd logs its frames. RIG=: another rig's directory (one at a time each;
# several rigs can run at once). A78SIM_GO=1: FujiNet Go
# Atari 7800's core. CONFIG=1: from the cartridge's CONFIG. ALIAS=name: the private golfd answers to
# that name too (the image that ships asks fujinet.online).
set -euo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
SCEN=$(realpath "$1")
OUT=$(realpath -m "$2")
RIG=$(realpath -m "${RIG:-$OUT/rig}")
FNPC=${FNPC:-$HOME/Workspace/fujinet-pc-rs232/build/dist}
NAME=${NAME-A78}
TABLE=${TABLE:-dev1}
ROOM=${ROOM-tcp://127.0.0.1:9916/?table=$TABLE}
DEVSET=${DEVSET-holes=3,bots=1,clock=0}
ROM=$(realpath "${ROM:-$HERE/r2r/atari7800/golf.a78}")
MAP=$(realpath "${MAP:-$HERE/build/a78/golf.map}")
BOIP=9989
mkdir -p "$RIG" "$OUT"
( cd "$HERE/server" && go build -o "$RIG/golfd" ./cmd/golfd && go build -o "$RIG/vcstap" ./cmd/vcstap )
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
# CONFIG=1: the cartridge boots its own CONFIG; host 1 is the SD, with ours on it
if [ "${CONFIG:-0}" = 1 ]; then
    printf '\n[Host1]\ntype=SD\nname=SD\n' >> "$RIG/fn/fnconfig.ini"
    cp "$ROM" "$RIG/fn/SD/golf.a78"
    ROM=-
fi
[ -n "$NAME" ] && printf '%s' "$NAME" > "$RIG/fn/SD/FujiNet/00010100.key"
[ -n "$ROOM" ] && printf '%s' "$ROOM" > "$RIG/fn/SD/FujiNet/00010114.key"
rm -rf "${OUT:?}/tap"; mkdir -p "$OUT/tap"
export RIG OUT HERE SCEN ROM MAP DEVSET BOIP EXTRA=${EXTRA:-} DEBUG=${DEBUG:-} ALIAS=${ALIAS:-} VIA=${VIA:-9914}
exec unshare -rnmp --fork --kill-child=KILL --mount-proc bash -c '
    ip link set lo up
    if [ -n "$ALIAS" ]; then
        printf "127.0.0.1 localhost %s\n" "$ALIAS" > "$RIG/hosts"
        printf "hosts: files\n" > "$RIG/nsswitch.conf"
        mount --bind "$RIG/hosts" /etc/hosts
        mount --bind "$RIG/nsswitch.conf" /etc/nsswitch.conf
    fi
    GOLF_STREAM_DEBUG=$DEBUG "$RIG/golfd" -stream :9914 -seed 7 -devset "$DEVSET" > "$OUT/server.log" 2>&1 &
    ( cd "$RIG/fn" && exec ./fujinet -u http://127.0.0.1:8001 > "$OUT/fn.log" 2>&1 ) &
    "$RIG/vcstap" -listen 127.0.0.1:9916 -server 127.0.0.1:$VIA -out "$OUT/tap" > "$OUT/tap/tap.log" 2>&1 &
    for i in $(seq 60); do ss -ltn | grep -q ":9914 " && ss -ltn | grep -q ":$BOIP " && break; sleep 0.25; done
    if [ -n "$EXTRA" ]; then bash -c "$EXTRA" > "$OUT/extra.log" 2>&1 & fi
    code=0
    FUJINET_TCP=127.0.0.1:$BOIP A78SIM_THROTTLE=1 python3 "$HERE/tools/a78sim/a78sim.py" "$ROM" "$MAP" "$SCEN" "$OUT" > "$OUT/run.log" 2>&1 || code=$?
    tail -${TAIL:-4} "$OUT/run.log"
    exit $code
'
