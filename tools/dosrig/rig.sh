#!/usr/bin/env bash
# rig.sh -- the MS-DOS client live: a private golfd, a fujinet-pc (the RS232
# build) on BoIP, and MAME's IBM PC (or PCjr) with FUJINET.SYS on its serial
# port, its null modem a socket to that FujiNet (tools/dossim/dossim.py),
# all in a network namespace of their own (unshare -rn). FujiBarrage's
# tools/dosrig/rig.sh, for golfd as tools/a2rig/rig.sh.
#
#   tools/dosrig/rig.sh SCENARIO OUTDIR
#
# VER=cga (default), jr or vga: which of the three programs, and its
# machine: GOLF on MAME's ibm5150 with CGA; GOLFVGA on the same with
# -isa1 vga; GOLFJR on the PCjr with 128K (MAME 0.289's PCjr does not boot:
# ~/Workspace/mame/mamed, 0.263, through a folder of links in RIG;
# FUJINET.SYS on its one serial port, PORT=2, at 9600).
#
# Uses build/msdos's programs as built (make msdos; BDIR= another folder,
# e.g. build/msdos-test) and builds the server into RIG. golfd on 9914 with
# DEVSET (golfd -devset; default holes=3,bots=1,clock=0: its bots fill the
# room when the host starts, and the PC is the host), and a copy of
# fujinet-pc-rs232's dist (FNPC; never the live one) with the lobby's
# appkeys seeded: name NAME (DOS), server tcp://127.0.0.1:9914/?table=TABLE
# (default dev1; ROOM= overrides, ROOM= empty: none, so the title, the name
# and the rooms: the default server of the build, localhost:9914, is the
# private one here). PROG names the program dossim watches and AUTOEXEC the
# line that starts it (default the program itself; AUTOEXEC=GSEL: the
# disk's own way). BAUD (default 115200; jr 9600) is FUJINET.SYS's and the
# null modem's, PORT its FUJI_PORT. The scenario is dossim.py's. EXTRA: a
# command run in the namespace first (e.g. tools/rigs/dropproxy.py).
# DEBUG=1: golfd logs every frame (GOLF_STREAM_DEBUG). MAMEX: more MAME
# arguments (-isa5 sblaster1_0: a game port). ALIAS=name: the private golfd
# answers to that name too (a disk built for production, started with no
# lobby keys, asks its own default server: ALIAS=fujinet.online NAME= ROOM=).
# Never the production server or the lobby.
set -euo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
SCEN=$(realpath "$1")
OUT=$(realpath -m "$2")
VER=${VER:-cga}
RIG=$(realpath -m "${RIG:-$HERE/build/rig-msdos-$VER}")
FNPC=${FNPC:-$HOME/Workspace/fujinet-pc-rs232/build/dist}
BOOT=${BOOT:-$HOME/Vintage/IBM 5160 PCXT/fn-dos21.img}
NAME=${NAME-DOS}
TABLE=${TABLE:-dev1}
ROOM=${ROOM-tcp://127.0.0.1:9914/?table=$TABLE}
DEVSET=${DEVSET-holes=3,bots=1,clock=0}
BOIP=${BOIP:-1989}
B=$(realpath "${BDIR:-$HERE/build/msdos}")
mkdir -p "$RIG" "$OUT"
MACHINE=ibm5150
MAMEDIR=${MAME:-$HOME/Workspace/mame}
RAMOPT=
case "$VER" in
cga) GAME=GOLF; MAMEARGS="" ;;
vga) GAME=GOLFVGA; MAMEARGS="-isa1 vga" ;;
jr)  GAME=GOLFJR; MAMEARGS=""; MACHINE=ibmpcjr
     BAUD=${BAUD:-9600}; PORT=${PORT:-2}
     if [ -z "${MAME:-}" ]; then        # the older MAME, as ./mame beside its roms
         mkdir -p "$RIG/mamed"
         ln -sfn "$HOME/Workspace/mame/mamed" "$RIG/mamed/mame"
         ln -sfn "$HOME/Workspace/mame/roms" "$RIG/mamed/roms"
         MAMEDIR=$RIG/mamed
         RAMOPT=-ramsize
     fi ;;
*)   echo "VER=cga, jr or vga" >&2; exit 2 ;;
esac
BAUD=${BAUD:-115200}
PORT=${PORT:-1}
MAMEARGS="$MAMEARGS ${MAMEX:-}"
PROG=${PROG:-$GAME}
prog=$(echo "$PROG" | tr A-Z a-z)
AUTOEXEC=${AUTOEXEC:-$PROG}
( cd "$HERE/server" && go build -o "$RIG/golfd" ./cmd/golfd )

# FujiNet: the binary and its data, a fresh SD with the appkeys, the config
# without the cloud sections, BoIP on our port
mkdir -p "$RIG/fn/SD/FujiNet"
rm -f "$RIG/fn/fujinet"         # (the last run's may still be ending: its file can't be written over)
cp "$FNPC/fujinet" "$RIG/fn/"
cp -a "$FNPC/data" "$RIG/fn/"
python3 - "$FNPC/fnconfig.ini" "$RIG/fn/fnconfig.ini" "$BOIP" "$BAUD" "$RIG/fn/SD/FujiNet" "$NAME" "$ROOM" <<'PY'
import os, re, sys
out, sec = [], ""
for line in open(sys.argv[1]).read().splitlines():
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
    if sec == "Serial" and line.startswith("baud="):
        line = "baud=" + sys.argv[4]
    out.append(line)
open(sys.argv[2], "w").write("\n".join(out) + "\n")
# the lobby's appkeys (creator 1, app 1): key 0 the name, key 14h the room
keys = {"00010100.key": sys.argv[6], "00010114.key": sys.argv[7]}
for name, value in keys.items():
    path = os.path.join(sys.argv[5], name)
    if value:
        open(path, "w").write(value)
    elif os.path.exists(path):
        os.unlink(path)
PY

# the boot disk: FUJINET.SYS on the serial port at BAUD
cp "$BOOT" "$RIG/boot.img"
printf 'DEVICE=FUJINET.SYS FUJI_PORT=%s FUJI_BPS=%s\r\n' "$PORT" "$BAUD" > "$RIG/config.sys"
mcopy -o -i "$RIG/boot.img" "$RIG/config.sys" ::CONFIG.SYS

export RIG OUT DEVSET BAUD BOIP HERE SCEN B GAME PROG prog MAMEARGS MACHINE MAMEDIR RAMOPT AUTOEXEC
export EXTRA=${EXTRA:-} DEBUG=${DEBUG:-} SECONDS_MAX=${SECONDS_MAX:-600} ALIAS=${ALIAS:-}
exec unshare -rn ${ALIAS:+-m} bash -c '
    ip link set lo up
    if [ -n "$ALIAS" ]; then
        printf "127.0.0.1 localhost %s\n" "$ALIAS" > "$RIG/hosts"
        printf "hosts: files\n" > "$RIG/nsswitch.conf"
        mount --bind "$RIG/hosts" /etc/hosts
        mount --bind "$RIG/nsswitch.conf" /etc/nsswitch.conf
    fi
    GOLF_STREAM_DEBUG=$DEBUG "$RIG/golfd" -stream :9914 -seed 7 -devset "$DEVSET" > "$OUT/server.log" 2>&1 &
    srv=$!
    ( cd "$RIG/fn" && exec ./fujinet > "$OUT/fujinet.log" 2>&1 ) &
    fn=$!
    others=
    trap "kill $srv $fn \$others 2>/dev/null; true" EXIT
    for i in $(seq 40); do ss -ltn | grep -q ":9914 " && ss -ltn | grep -q ":$BOIP " && break; sleep 0.25; done
    if [ -n "$EXTRA" ]; then bash -c "$EXTRA" > "$OUT/extra.log" 2>&1 & others="$!"; fi
    if [ -n "$RAMOPT" ]; then export DOSSIM_RAMOPT=$RAMOPT DOSSIM_RAM=128K; fi
    MAME="$MAMEDIR" DOSSIM_MACHINE=$MACHINE DOSSIM_BOOT="$RIG/boot.img" DOSSIM_FUJINET=127.0.0.1:$BOIP \
    DOSSIM_BAUD=$BAUD DOSSIM_PROG=$PROG DOSSIM_AUTOEXEC="$AUTOEXEC" DOSSIM_MAMEARGS="$MAMEARGS" \
    DOSSIM_SECONDS=$SECONDS_MAX \
    DOSSIM_FILES="$B/golf.exe $B/golfjr.exe $B/golfvga.exe $B/gsel.com" \
        python3 "$HERE/tools/dossim/dossim.py" "$B/$prog.exe" "$B/$prog.map" "$SCEN" "$OUT"
'
