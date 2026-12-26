#!/usr/bin/env bash
# rig.sh -- the 5200 client live: a private golfd, FujiNet-PC (the rs232
# build: the 5200 cartridge's bus over BoIP) and MAME's 5200, all in a
# network namespace of their own (unshare -rn), so nothing reaches the real
# server (FujiBlast's tools/a52sim/rig.sh, for golfd as the other ports'
# rigs).
#
#   tools/a52sim/rig.sh SCENARIO OUTDIR
#
# Uses r2r/atari5200/golf.a52 as built (a playable build: no TEST=1) and
# build/a52/golf.map. Starts golfd on 9914 with DEVSET (golfd
# -devset; default holes=3,bots=1,clock=0: the dev rooms' bots fill
# the room when the host starts), a copy of fujinet-pc-rs232 (BoIP 9988, web
# 8014) with the lobby's appkeys seeded: name NAME (default A52), server
# tcp://127.0.0.1:9914/?table=TABLE (default dev1; ROOM= overrides, ROOM=
# empty: none, so the menu). Then a52sim.py on SCENARIO, throttled (the
# server's clock is wall time); SECS the run's limit (300). EXTRA: a
# command run in the namespace first (a proxy in front of the server:
# tools/rigs). RIG= another rig directory for a second rig at once (give it
# its own OUTDIR). A52WAV=file records the sound. TAIL: the lines of
# a52sim's output kept (40). ALIAS=name: the private golfd answers to
# that host name too, in the namespace alone (its own /etc/hosts): for a
# cartridge built with SERVER=name:9914. Never the production
# server or the lobby. GO=1: FujiNet Go Atari 5200's own core in MAME's
# place (tools/atarisim/gorun52, `make -C tools/atarisim gorun52`): it counts
# ANTIC's cycles, which MAME does not; pictures are OUTDIR/NAME.xrgb, and a
# scenario's `film NAME N` holds N frames of a screen to each other.
set -euo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
SCEN=$(realpath "$1")
OUT=$(realpath -m "$2")
RIG=$(realpath -m "${RIG:-$HERE/build/rig-a52}")
NAME=${NAME-A52}
TABLE=${TABLE:-dev1}
ROOM=${ROOM-tcp://127.0.0.1:9914/?table=$TABLE}
DEVSET=${DEVSET-holes=3,bots=1,clock=0}
SECS=${SECS:-300}
CART=${CART:-$HERE/r2r/atari5200/golf.a52}
MAP=${MAP:-$HERE/build/a52/golf.map}
FNPC_DIST=${FNPC_DIST:-$HOME/Workspace/fujinet-pc-rs232/build/dist}
mkdir -p "$RIG" "$OUT"
( cd "$HERE/server" && go build -o "$RIG/golfd" ./cmd/golfd )

rm -rf "$RIG/fn"; mkdir -p "$RIG/fn/SD/FujiNet"
cp -a "$FNPC_DIST/fujinet" "$FNPC_DIST/run-fujinet" "$FNPC_DIST/data" "$RIG/fn/"
python3 - "$FNPC_DIST/fnconfig.ini" "$RIG/fn/fnconfig.ini" <<'PY'
import re, sys
out, sec = [], ""
for line in open(sys.argv[1]).read().splitlines():
    line = line.rstrip("\r")
    m = re.match(r"\[(.*)\]", line)
    if m:
        sec = m.group(1)
    if sec in ("GoogleDrive", "S3", "OneDrive"):
        continue
    if sec == "General" and line.startswith("configenabled="):
        line = "configenabled=0"
    if sec == "BOIP" and line.startswith("port="):
        line = "port=9988"
    if sec == "BOIP" and line.startswith("enabled="):
        line = "enabled=1"
    out.append(line)
open(sys.argv[2], "w").write("\n".join(out) + "\n")
PY
[ -n "$NAME" ] && printf '%s' "$NAME" > "$RIG/fn/SD/FujiNet/00010100.key"
[ -n "$ROOM" ] && printf '%s' "$ROOM" > "$RIG/fn/SD/FujiNet/00010114.key"

export RIG OUT HERE SCEN CART MAP DEVSET EXTRA SECS A52WAV TAIL ALIAS GO
exec unshare -rn ${ALIAS:+-m} bash -c '
    ip link set lo up
    if [ -n "${ALIAS:-}" ]; then
        printf "127.0.0.1 localhost %s\n" "$ALIAS" > "$RIG/hosts"
        printf "hosts: files\n" > "$RIG/nsswitch.conf"
        mount --bind "$RIG/hosts" /etc/hosts
        mount --bind "$RIG/nsswitch.conf" /etc/nsswitch.conf
    fi
    GOLF_STREAM_DEBUG=${DEBUG:-} "$RIG/golfd" -stream :9914 -seed 7 -devset "$DEVSET" > "$OUT/server.log" 2>&1 &
    srv=$!
    ( cd "$RIG/fn" && exec setsid ./run-fujinet -u http://127.0.0.1:8014 -c fnconfig.ini -s SD ) \
        > "$OUT/fn.log" 2>&1 &
    fn=$!
    pids=
    trap "kill -- -$fn $srv \$pids 2>/dev/null; true" EXIT
    for i in $(seq 40); do ss -ltn | grep -q ":9914 " && break; sleep 0.25; done
    for i in $(seq 40); do ss -ltn | grep -q ":9988 " && break; sleep 0.25; done
    if [ -n "${EXTRA:-}" ]; then bash -c "$EXTRA" > "$OUT/extra.log" 2>&1 & pids="$pids $!"; fi
    sleep 1
    if [ -n "${GO:-}" ]; then
        timeout "$SECS" "$HERE/tools/atarisim/gorun52" 127.0.0.1:9988 "$MAP" "$SCEN" "$OUT" "$CART" 2>&1 | tail -"${TAIL:-40}"
    else
        FUJINET_TCP=127.0.0.1:9988 A52SIM_THROTTLE=1 A52SIM_SECONDS=$SECS \
            python3 "$HERE/tools/a52sim/a52sim.py" "$CART" "$MAP" "$SCEN" "$OUT" 2>&1 | tail -"${TAIL:-40}"
    fi
'
