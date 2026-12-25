#!/usr/bin/env bash
# rig.sh -- the Master System client live: a private golfd, a fujinet-pc (the RS232
# build) on BoIP and FujiNet Go SMS's core (tools/smssim/smsrun, in real
# time), all in a network namespace of their own (unshare -rn), so nothing
# reaches the real server. FujiBarrage's; the server's side is
# tools/arcrig/rig.sh's.
#
#   tools/smssim/rig.sh SCENARIO OUTDIR
#
# Uses r2r/sms/golf.sms as built (ROM=, MAP= others). Starts golfd on 9914
# with DEVSET (golfd -devset; default holes=3,bots=1,clock=0: the dev rooms'
# bots fill the room when the host starts); a copy of fujinet-pc-rs232's dist
# (FNPC; never the live one) with the lobby's appkeys: name NAME (SMS),
# server tcp://127.0.0.1:9916/?table=TABLE (dev1; ROOM= overrides, ROOM=
# empty: none, so the title and the rooms). The link goes through a tap
# (server/cmd/vcstap on 9916; VIA what it dials, 9914), which writes the
# scenes and the STATEs that pass into OUTDIR/tap. EXTRA: a command run in
# the namespace first (a proxy that drops bytes, other players). DEBUG=1:
# golfd logs its frames. RIG=: another rig's directory (one at a time each;
# several rigs can run at once). ALIAS=name: the private golfd answers to
# that name too (the image that ships asks fujinet.online).
set -euo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
SCEN=$(realpath "$1")
OUT=$(realpath -m "$2")
RIG=$(realpath -m "${RIG:-$OUT/rig}")
FNPC=${FNPC:-$HOME/Workspace/fujinet-pc-rs232/build/dist}
NAME=${NAME-SMS}
TABLE=${TABLE:-dev1}
ROOM=${ROOM-tcp://127.0.0.1:9916/?table=$TABLE}
DEVSET=${DEVSET-holes=3,bots=1,clock=0}
ROM=$(realpath "${ROM:-$HERE/r2r/sms/golf.sms}")
MAP=$(realpath "${MAP:-$HERE/build/sms/golf.map}")
BOIP=9988
mkdir -p "$RIG" "$OUT"
( cd "$HERE/server" && go build -o "$RIG/golfd" ./cmd/golfd && go build -o "$RIG/vcstap" ./cmd/vcstap )
[ -x "$HERE/tools/smssim/smsrun" ] || "$HERE/tools/smssim/build.sh"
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
[ -n "$NAME" ] && printf '%s' "$NAME" > "$RIG/fn/SD/FujiNet/00010100.key"
[ -n "$ROOM" ] && printf '%s' "$ROOM" > "$RIG/fn/SD/FujiNet/00010114.key"
rm -rf "${OUT:?}/tap"; mkdir -p "$OUT/tap"
export MACHINE=${MACHINE:-} MAME=${MAME:-$HOME/Workspace/mame/mame} RIG OUT HERE SCEN ROM MAP DEVSET BOIP EXTRA=${EXTRA:-} DEBUG=${DEBUG:-} ALIAS=${ALIAS:-} VIA=${VIA:-9914}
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
    if [ -n "$MACHINE" ]; then
        # MAME (its FujiNet cartridge), a Lua script for the scenario
        cd "$OUT" && FUJINET_TCP=127.0.0.1:$BOIP timeout ${LIMIT:-600} "$MAME" "$MACHINE" -rompath "$(dirname "$MAME")/roms" \
            -slot fujinet -cart "$ROM" -video none -sound none -joystickprovider none -skip_gameinfo -autoboot_delay 0 \
            -autoboot_script "$SCEN" -snapshot_directory "$OUT" -snapview native -cfg_directory "$OUT" \
            -nvram_directory "$OUT" > "$OUT/run.log" 2>&1 || code=$?
        tail -${TAIL:-4} "$OUT/run.log"
        exit $code
    fi
    SMSRUN_BOIP=127.0.0.1:$BOIP SMSRUN_THROTTLE=1 "$HERE/tools/smssim/smsrun" "$ROM" "$MAP" "$SCEN" "$OUT" > "$OUT/run.log" 2>&1 || code=$?
    tail -${TAIL:-4} "$OUT/run.log"
    exit $code
'
