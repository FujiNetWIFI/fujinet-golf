#!/usr/bin/env bash
# zxprobe.sh OUTDIR STEPS -- tools/zxgo/zxprobe (the FujiNet Go Spectrum
# desktop's core, its in-process FujiNet) in a network namespace of its own,
# with a private golfd in it unless SERVER=no (never the production server:
# fujinet.online cannot be reached from there). Env:
#   TAP      the tape (default r2r/zxspectrum-rig/golf.tap: make zxspectrum RIG=1); its .map beside it
#   DEVSET   golfd -devset (default holes=3,bots=2)
#   ARGS     more of golfd's arguments
#   NAME     the name appkey (default ZX; empty: none); ROOM the room's
#            (default tcp://127.0.0.1:9914/?table=dev1; empty: none)
#   NETEM    "delay 30ms 5ms": an internet on the server's port, each way
#   EXTRA    a command run in the namespace after the server ($SRVPID), e.g.
#            a tools/rigs proxy (ROOM then names its port)
#   ALIAS    a host name that is this machine in there (fujinet.online: a
#            shipping tape's own default server, with NAME= ROOM=)
#   TMO      seconds before the probe is stopped (default 900)
#   FNLIB    libfujinet (default the desktop's tools/fujinet/work/out/libfujinet.so)
set -euo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
OUT=$(realpath -m "$1")
STEPS=$(realpath -m "$2")
TAP=$(realpath -m "${TAP:-$HERE/r2r/zxspectrum-rig/golf.tap}")
MAP=${TAP%.tap}.map
FNLIB=$(realpath -m "${FNLIB:-$HOME/Workspace/fujinet-go-spectrum-desktop/tools/fujinet/work/out/libfujinet.so}")
for file in "$TAP" "$MAP" "$STEPS" "$FNLIB"; do
    [ -f "$file" ] || { echo "zxprobe.sh: no $file" >&2; exit 2; }
done
[ "$HERE/tools/zxgo/zxprobe" -nt "$HERE/tools/zxgo/zxprobe.c" ] || "$HERE/tools/zxgo/build.sh"
rm -rf "$OUT"; mkdir -p "$OUT"
cp "$TAP" "$OUT/golf.tap"               # (the run's own)
cp "$MAP" "$OUT/golf.map"
TAP=$OUT/golf.tap MAP=$OUT/golf.map
[ "${SERVER:-}" = no ] || ( cd "$HERE/server" && go build -o "$OUT/golfd" ./cmd/golfd )
if [ -n "${ALIAS:-}" ]; then
    printf '127.0.0.1 localhost %s\n::1 localhost\n' "$ALIAS" > "$OUT/hosts"
    echo 'hosts: files' > "$OUT/nsswitch.conf"
fi
export ALIAS="${ALIAS:-}"
export OUT TAP MAP STEPS FNLIB HERE NETEM="${NETEM:-}" EXTRA="${EXTRA:-}" TMO="${TMO:-900}" SERVER="${SERVER:-}"
export DEVSET="${DEVSET-holes=3,bots=2}" ARGS="${ARGS:-}" FONT="$HERE/server/internal/zx/font8.bin"
unshare -rnm bash -c '
    ip link set lo up
    if [ -n "$ALIAS" ]; then
        mount --bind "$OUT/hosts" /etc/hosts
        mount --bind "$OUT/nsswitch.conf" /etc/nsswitch.conf
    fi
    if [ -n "$NETEM" ]; then
        tc qdisc add dev lo root handle 1: prio bands 4
        tc qdisc add dev lo parent 1:4 handle 40: netem $NETEM
        tc filter add dev lo parent 1: protocol ip prio 1 u32 match ip dport 9914 0xffff flowid 1:4
        tc filter add dev lo parent 1: protocol ip prio 1 u32 match ip sport 9914 0xffff flowid 1:4
    fi
    trap "kill -9 \$(jobs -p) 2>/dev/null; true" EXIT
    if [ "$SERVER" != no ]; then
        mkdir -p "$OUT/server"
        "$OUT/golfd" -stream :9914 -web "" -data "$OUT/server" -devset "$DEVSET" $ARGS > "$OUT/server.log" 2>&1 &
        export SRVPID=$!
        for try in $(seq 40); do ss -ltn | grep -q ":9914 " && break; sleep 0.25; done
    fi
    if [ -n "$EXTRA" ]; then bash -c "$EXTRA" > "$OUT/extra.log" 2>&1 & fi
    env -u WAYLAND_DISPLAY -u DISPLAY SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy timeout -s KILL "$TMO" \
        "$HERE/tools/zxgo/zxprobe" "$OUT" "$MAP" "$TAP" "$FNLIB" "$STEPS" > "$OUT/stdout.txt" 2>&1
' || true
tail -n 6 "$OUT/probe.txt"
[ "$(tail -n 1 "$OUT/probe.txt" | cut -c10-)" = PASS ]
