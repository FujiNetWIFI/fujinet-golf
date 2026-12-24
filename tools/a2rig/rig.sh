#!/usr/bin/env bash
# rig.sh -- the Apple II client live: a private server and a2rig (AppleWin's
# core with an in-process FujiNet on SmartPort over SLIP), all in a network
# namespace of their own (unshare -rn). (FujiBarrage's tools/a2rig/rig.sh;
# the Apple II's counterpart of tools/atarisim/rig.sh.)
#
#   tools/a2rig/rig.sh SCRIPT OUTDIR
#
# Uses r2r/apple2/golf.po as built (BUILD=1: `make apple2` first) and builds
# the server into RIG. Starts golfd on 9914 (its bots fill the room when the
# host starts: the Apple is the host) and a2rig with the disk in FujiNet's
# slot 1 from its SD and the lobby's appkeys seeded: name NAME (A2), server
# tcp://127.0.0.1:9914/?table=TABLE (default dev1; ROOM= overrides, ROOM=
# empty: none, so the title and the rooms). DEVSET: the dev rooms' settings
# (golfd -devset; default holes=3,bots=1,clock=0: the Apple shoots first).
# FujiNet is fujinet-go-apple2-desktop's libfujinet.so (A2D).
#
# MODE=hgr or dhgr: the program (the loader is told, as a program switching
# to the other tells it; left out, the loader looks at the machine: an
# enhanced //e with 128K, so double hi-res). MONO=1: hi-res with a
# one-colour screen's fills. The maps are build/apple2/golf-<mode>.map:
# @symbol[+n] in the script stands for that address, in hex.
#
# The script is a2rig's language (a2rig.c). FAST=1 runs frames flat out
# (never for play: the server keeps real time). NOMOCK=1: no Mockingboard.
# A2MACHINE="Apple ][+": that machine (with MODE=hgr), not the enhanced //e;
# NODISK2=1 with it, and the script types PR#7 (scripts/iiplus.txt): a II+
# starts only a Disk II by itself.
# EXTRA: a command run in the namespace (in the background) before a2rig,
# e.g. a proxy in front of the server. ALIAS=name: the private golfd answers
# to that host name too, in the namespace alone: for an image built with
# SERVER=name:9914, before it goes anywhere. The copied FujiNet config loses
# its cloud sections (they hold tokens). Kills what it started when a2rig
# ends. Never the production server or the lobby.
set -euo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
SCRIPT=$(realpath "$1")
OUT=$(realpath -m "$2")
RIG=$(realpath -m "${RIG:-$HERE/build/rig-apple2}")
A2D=${A2D:-$HOME/Workspace/fujinet-go-apple2-desktop}
FNOUT=$A2D/tools/fujinet/work/out
NAME=${NAME-A2}
TABLE=${TABLE:-dev1}
ROOM=${ROOM-tcp://127.0.0.1:9914/?table=$TABLE}
MODE=${MODE:-dhgr}
A2RIG=$HERE/tools/a2rig/a2rig
mkdir -p "$RIG" "$OUT"

if [ "${BUILD:-0}" = 1 ]; then
    ( cd "$HERE" && make apple2 > "$RIG/build.log" 2>&1 ) || { tail -20 "$RIG/build.log"; exit 1; }
fi
make -s -C "$HERE/tools/a2rig" a2rig
( cd "$HERE/server" && go build -o "$RIG/golfd" ./cmd/golfd )

# the script, its symbols resolved; before it, what the loader is to load
python3 - "$HERE/build/apple2/golf-$MODE.map" "$SCRIPT" "$OUT/script.txt" "$MODE" "${MONO:-}" <<'PY'
import re, sys
t = open(sys.argv[1]).read().split("Exports list by name:")[1].split("Exports list by value:")[0]
s = {n: int(a, 16) for n, a in re.findall(r"(\S+)\s+([0-9A-F]{6})\s+\S+", t)}
def addr(m):
    n = m.group(1)
    return "0x%x" % ((s["_" + n] if "_" + n in s else s[n]) + int(m.group(2) or "0", 0))
flags = 0x80 | (1 if sys.argv[4] == "dhgr" else 0) | (2 if sys.argv[5] else 0)
src = "poke 0x300 0x47\npoke 0x301 0x46\npoke 0x302 0x%x\n" % flags + open(sys.argv[2]).read()
open(sys.argv[3], "w").write(re.sub(r"@(\w+)(?:\+(\w+))?", lambda m: addr(m), src))
PY

# FujiNet's root: the desktop's runtime tree, booting our disk
rm -rf "${RIG:?}/fn"; mkdir -p "$RIG/fn/SD/FujiNet"
cp -a "$FNOUT/data" "$RIG/fn/"
python3 - "$FNOUT/fnconfig.ini" "$RIG/fn/fnconfig.ini" <<'PY'
import re, sys
out, sec = [], ""
for line in open(sys.argv[1]).read().splitlines():
    m = re.match(r"\[(.*)\]", line)
    if m:
        sec = m.group(1)
    if sec in ("GoogleDrive", "S3", "OneDrive"):
        continue
    if sec == "General" and line.startswith("configenabled="):
        line = "configenabled=0"
    if sec == "BOIP" and line.startswith("host="):
        line = "host=127.0.0.1"
    if sec == "BOIP" and line.startswith("port="):
        line = "port=1985"
    out.append(line)
out += ["", "[Mount1]", "hostslot=1", "path=/golf.po", "mode=r"]
open(sys.argv[2], "w").write("\n".join(out) + "\n")
PY
cp "$HERE/r2r/apple2/golf.po" "$RIG/fn/SD/golf.po"
[ -n "$NAME" ] && printf '%s' "$NAME" > "$RIG/fn/SD/FujiNet/00010100.key"
[ -n "$ROOM" ] && printf '%s' "$ROOM" > "$RIG/fn/SD/FujiNet/00010114.key"

DEVSET=${DEVSET-holes=3,bots=1,clock=0}
export RIG OUT A2RIG FNOUT EXTRA FAST DEVSET NOMOCK ALIAS A2MACHINE NODISK2
exec unshare -rn ${ALIAS:+-m} bash -c '
    ip link set lo up
    if [ -n "${ALIAS:-}" ]; then
        printf "127.0.0.1 localhost %s\n" "$ALIAS" > "$RIG/hosts"
        printf "hosts: files\n" > "$RIG/nsswitch.conf"
        mount --bind "$RIG/hosts" /etc/hosts
        mount --bind "$RIG/nsswitch.conf" /etc/nsswitch.conf
    fi
    GOLF_STREAM_DEBUG=${DEBUG:-} "$RIG/golfd" -stream :9914 -seed 7 -devset "$DEVSET" > "$RIG/server.log" 2>&1 &
    srv=$!
    bots=
    trap "kill $srv \$bots 2>/dev/null; true" EXIT
    for i in $(seq 40); do ss -ltn | grep -q ":9914 " && break; sleep 0.25; done
    if [ -n "${EXTRA:-}" ]; then bash -c "$EXTRA" > "$RIG/extra.log" 2>&1 & bots="$bots $!"; fi
    "$A2RIG" ${FAST:+-fast} -fn "$FNOUT/libfujinet.so" "$RIG/fn" "$OUT/script.txt" "$OUT" \
        > "$OUT/a2rig.log" 2>&1 || true
    echo "a2rig exit $?" >> "$OUT/a2rig.log"
    grep -v "^$" "$OUT/a2rig.log" | tail -40
'
