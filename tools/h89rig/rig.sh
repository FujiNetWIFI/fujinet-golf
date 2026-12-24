#!/usr/bin/env bash
# rig.sh -- the H89 client live: a private golfd and fujinet-go-h89-desktop's
# headless H89 (its FujiNet in process), in a network namespace of their own
# (unshare -rn), so nothing reaches the real server. FujiBarrage's
# tools/h89rig/rig.sh.
#
#   tools/h89rig/rig.sh SCENARIO OUTDIR
#
# Uses r2r/h89-cpm/golf.h8d as built (make h89-cpm H89_RIG_KEYS=1; OS=hdos:
# r2r/h89-hdos, HDOS from the boot disk, FN0=1 from the FujiNet's FN0:;
# DISK= and MAP= another build's). Starts golfd on 9914 with DEVSET (golfd
# -devset; default holes=3,bots=1,clock=0: the dev rooms' bots fill the room
# when the host starts, and the H89 is the host); the lobby's appkeys are
# seeded: name NAME (default H89), server tcp://127.0.0.1:9914/?table=TABLE
# (default dev1; ROOM= overrides, ROOM= empty: none, so the title and the
# rooms). SCENARIO is tools/h89sim's (live: no warp). EXTRA: a command run in
# the namespace in the background (a proxy in front of the server: tools/rigs,
# with ROOM= through it; another player: $RIG/golfbot). fujinet.online is the
# private server in there too (a hosts file over /etc/hosts), so NAME= ROOM=
# tries the no-lobby path of a disk built for production. SET: the H89's
# switches (H89SIM_SET, e.g. switches.sw401=8d: a terminal at 19200 baud).
# PACE=1: the FujiNet card answers at a real card's pace, a byte every 10 ms
# to a program that does not come back for it within 2 (the runner
# tools/h89rig/pace/mkrunner.sh builds). UART=1: that runner's console port
# as a real one: the 8250's transmitter interrupts and keeps its divisor's
# time, the terminal takes ESC r (so the line really goes to 19200 baud).
# Never two at once: the H89's ports are fixed. Never the production server.
set -euo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
SCEN=$(realpath "$1")
OUT=$(realpath -m "$2")
RIG=$(realpath -m "${RIG:-$HERE/build/rig-h89}")
NAME=${NAME-H89}
TABLE=${TABLE:-dev1}
ROOM=${ROOM-tcp://127.0.0.1:9914/?table=$TABLE}
DEVSET=${DEVSET-holes=3,bots=1,clock=0}
OS=${OS:-cpm}
mkdir -p "$RIG" "$OUT"
( cd "$HERE/server" && go build -o "$RIG/golfd" ./cmd/golfd && go build -o "$RIG/golfbot" ./cmd/golfbot )
DISK=${DISK:-$HERE/r2r/h89-$OS/golf.h8d}
MAP=${MAP:-$HERE/r2r/h89-$OS/golf.map}
[ "$OS" = hdos ] && export H89SIM_OS=hdos
[ "${FN0:-}" = 1 ] && export H89SIM_FN0=1
[ -n "${SET:-}" ] && export H89SIM_SET="$SET"
if [ "${PACE:-}" = 1 ] || [ "${UART:-}" = 1 ]; then
    [ -x "$HERE/build/rig-h89-pace/h89_session_run" ] || "$HERE/tools/h89rig/pace/mkrunner.sh" > /dev/null
    export H89SIM_RUNNER="$HERE/build/rig-h89-pace/h89_session_run"
    export FUJINET_LIB_DIR="${H89SIM_RIG:-$HOME/Workspace/fujinet-go-h89-desktop-main}/tools/fujinet/work/out"
    [ "${PACE:-}" = 1 ] && export H89_CARD_ESP32_PACE=1
    [ "${UART:-}" = 1 ] && export H89_UART_REAL=1
fi
export RIG OUT HERE TABLE EXTRA SCEN DISK MAP NAME ROOM DEVSET
printf '127.0.0.1 localhost fujinet.online\n' > "$RIG/hosts"
printf 'hosts: files\n' > "$RIG/nsswitch.conf"
exec unshare -rnm bash -c '
    mount --bind "$RIG/hosts" /etc/hosts
    mount --bind "$RIG/nsswitch.conf" /etc/nsswitch.conf
    ip link set lo up
    GOLF_STREAM_DEBUG=${DEBUG:-} "$RIG/golfd" -stream :9914 -seed 7 -devset "$DEVSET" > "$OUT/server.log" 2>&1 &
    pids=$!
    trap "kill $pids 2>/dev/null; true" EXIT
    for i in $(seq 40); do ss -ltn | grep -q ":9914 " && break; sleep 0.25; done
    if [ -n "${EXTRA:-}" ]; then bash -c "$EXTRA" > "$OUT/extra.log" 2>&1 & pids="$pids $!"; fi
    H89SIM_FUJINET=1 H89SIM_NAME="$NAME" H89SIM_ROOM="$ROOM" \
        python3 "$HERE/tools/h89sim/h89sim.py" "$DISK" "$MAP" "$SCEN" "$OUT" > "$OUT/run.log" 2>&1 || true
    grep -v "^\[fujinet\]" "$OUT/run.log" | tail -40
'
