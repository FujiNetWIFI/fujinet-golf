#!/usr/bin/env bash
# rig.sh -- the Atari 2600 client live: the FujiNet Go 2600 desktop's Stella
# core with its in-process FujiNet (tools/a26sim/vprobe: the path a player
# runs it on), against a private golfd, in a namespace of their own (unshare
# -rn: no network but its own). Never the production server. Stella only.
#
#   tools/a26rig/rig.sh OUTDIR TOKEN...
#
# Going into a room asks PLAY or WATCH first: a script needs a KF10 for it
# before the waiting room's own.
#
# The tokens are vprobe's (rN: N frames at the television's rate; KFN: the
# button held N frames; sNAME, pNAME: a picture, a dump of the planes and
# the RAM). Uses build/a26-rig/golf.bin as built (BUILD=1: built first, for
# a server at 127.0.0.1:9914 with the dev rooms listed; ROM= another; PAL=1
# a PAL console and its image). golfd is built into RIG and started on 9914
# with DEVSET (default holes=3,bots=1,clock=0). The FujiNet's runtime is
# RT's (the desktop's: libfujinet.so, data, fnconfig.ini) in a fresh folder
# of its own under RIG, with an SD holding the lobby's appkeys: NAME
# (default VCS; empty: none) and the room, tcp://127.0.0.1:9916/?table=TABLE
# (TABLE default dev1; ROOM= overrides, empty: none, so the title and the
# room list). The SD as the run left it is OUTDIR/SD.
#
# The client's link goes through a tap (server/cmd/vcstap, on 9916), which
# passes every byte and keeps the documents the server sends in OUTDIR/tap:
# tools/a26rig/check.sh holds a dump and its pictures to them. The tap
# connects to golfd, or to port VIA: a proxy of tools/rigs started by EXTRA
# (a command run in the namespace before the console is switched on; a
# golfbot in the room is one too), e.g.
#   VIA=9915 EXTRA="python3 tools/rigs/dropproxy.py 9915 9914"
# NETEM: a far server (tc netem's words for the namespace's loopback, which
# every packet of the link crosses twice: the tap's hop and golfd's), e.g.
#   NETEM="delay 40ms 10ms loss 0.5%"
# LAG=INIT,STEP,JOB: the cartridge takes the real one's time, in 6507 cycles
# (tools/a26sim/mklag.py; the likely one: LAG=3500,260,40); LAGTXN=MS a
# transaction, LAGOPEN=MS more to open the connection.
set -euo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
OUT=$(realpath -m "$1"); shift
RIG=$(realpath -m "${RIG:-$HERE/build/rig-a26}")
RT=$(realpath -m "${RT:-$HERE/build/st-rt/rt}")
NAME=${NAME-VCS}
TABLE=${TABLE:-dev1}
VIA=${VIA:-9914}
TAP=9916
ROOM=${ROOM-tcp://127.0.0.1:$TAP/?table=$TABLE}
DEVSET=${DEVSET-holes=3,bots=1,clock=0}
BUILDDIR=build/a26-rig${PAL:+-pal}
if [ "${BUILD:-0}" = 1 ]; then
    ( cd "$HERE" && OUT=$BUILDDIR DEFSRV=127.0.0.1:$TAP DEVROOMS=1 tools/a26/build.sh > "$HERE/$BUILDDIR.log" 2>&1 ) \
        || { tail -20 "$HERE/$BUILDDIR.log"; exit 1; }
fi
ROM=$(realpath "${ROM:-$HERE/$BUILDDIR/golf.bin}")
PROBE=$HERE/tools/a26sim/vprobe
if [ -n "${LAG:-}${LAGTXN:-}${LAGOPEN:-}" ]; then
    PROBE=$PROBE-lag
    IFS=, read -r FNLAG_INIT FNLAG_STEP FNLAG_JOB <<< "${LAG:-0,0,0}"
    export FNLAG_INIT FNLAG_STEP FNLAG_JOB FNLAG_TXN=${LAGTXN:-0} FNLAG_OPEN=${LAGOPEN:-0}
    [ -x "$PROBE" ] || LAG=1 "$HERE/tools/a26sim/build.sh" >/dev/null
fi
[ -x "$PROBE" ] || "$HERE/tools/a26sim/build.sh" >/dev/null
mkdir -p "$RIG" "$OUT"
( cd "$HERE/server" && go build -o "$RIG/golfd" ./cmd/golfd && go build -o "$RIG/golfbot" ./cmd/golfbot \
    && go build -o "$RIG/vcstap" ./cmd/vcstap && go build -o "$RIG/vcscheck" ./cmd/vcscheck )
FNDIR=$(mktemp -d "$RIG/fn.XXXXXX")
ln -s "$RT/data" "$FNDIR/data"
ln -s "$RT/libfujinet.so" "$FNDIR/libfujinet.so"
cp "$RT/fnconfig.ini" "$FNDIR/fnconfig.ini"
mkdir -p "$FNDIR/SD/FujiNet"
[ -n "$NAME" ] && printf '%s' "$NAME" > "$FNDIR/SD/FujiNet/00010100.key"
# CONFIGBOOT=1: no cartridge image in the console: the FujiNet's CONFIG comes
# up, with the client on its SD card as golf.bin to be booted from there
CART=$ROM
if [ "${CONFIGBOOT:-0}" = 1 ]; then cp "$ROM" "$FNDIR/SD/golf.bin"; CART=-; fi
[ -n "$ROOM" ] && printf '%s' "$ROOM" > "$FNDIR/SD/FujiNet/00010114.key"
# the client's cells, for the probe's own player (aN)
CELLS=$(python3 - "$HERE/src/atari2600/gdefs.inc" <<'PY'
import re, sys
addr, out = 0x80, []
for line in open(sys.argv[1]):
    hit = re.match(r"\s+VAR\s+(\w+),(\d+)", line)
    if hit:
        out.append("%s=%X" % (hit.group(1), addr))
        addr += int(hit.group(2))
print(",".join(out))
PY
)
export CART
export PROBE OUT RIG ROM DEVSET HERE FNDIR VIA TAP CELLS EXTRA=${EXTRA:-} STREAM_DEBUG=${STREAM_DEBUG:-} NETEM=${NETEM:-}
exec unshare -rn bash -c '
    ip link set lo up
    if [ -n "$NETEM" ]; then tc qdisc add dev lo root netem $NETEM || { echo "rig: no netem ($NETEM)" >&2; exit 1; }; fi
    GOLF_STREAM_DEBUG=$STREAM_DEBUG "$RIG/golfd" -stream :9914 -devset "$DEVSET" > "$OUT/server.log" 2>&1 &
    server=$!
    extra=
    tap=
    trap "kill -9 $server \$extra \$tap 2>/dev/null; true" EXIT
    for try in $(seq 40); do ss -ltn | grep -q ":9914 " && break; sleep 0.25; done
    if [ -n "$EXTRA" ]; then bash -c "$EXTRA" > "$OUT/extra.log" 2>&1 & extra=$!; fi
    for try in $(seq 40); do ss -ltn | grep -q ":$VIA " && break; sleep 0.25; done
    "$RIG/vcstap" -listen 127.0.0.1:$TAP -server 127.0.0.1:$VIA -out "$OUT/tap" & tap=$!
    for try in $(seq 40); do ss -ltn | grep -q ":$TAP " && break; sleep 0.25; done
    SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy FUJINET_LIB_DIR="$FNDIR" \
        stdbuf -o0 "$PROBE" "$OUT" "$CART" "$FNDIR/libfujinet.so" "$FNDIR" -- "$@" > "$OUT/probe.txt" 2>&1
    mkdir -p "$OUT/SD" && cp -r "$FNDIR/SD/." "$OUT/SD/" 2>/dev/null || true
' rig "$@"
