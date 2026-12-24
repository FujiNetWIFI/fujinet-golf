#!/usr/bin/env bash
# 86box.sh -- FujiNet Golf's speed on a real PC's timing: 86Box (cycle-exact:
# a 4.77 MHz 8088 with CGA's wait states, a PCjr, an 8 MHz 8086 with VGA
# ...), headless. MAME's 8088 runs two or three times too fast to time
# anything. From FujiBarrage's and FujiBlast's tools/dosrig/86box.sh.
#
#   tools/dosrig/86box.sh SECONDS OUTDIR
#
# Offline (the default): a `make -f tools/msdos/build.mk TEST=1 STATS=1`
# program (build/msdos-stats-test; src/msdos/stats.c) started by
# AUTOEXEC.BAT with no FUJINET.SYS: it draws the fixture's scenes, puts the
# things on them, runs a swing's gauge and plays the fixture's drive, and
# writes A:\LAG.TXT (what each cost: stats.c's head says what the lines
# are), A:\PROF.BIN (tools/dosrig/prof86.py with the program's map) and
# A:\SCREEN.BIN (the screen's memory with scene 1 and its things: held here
# to src/msdos/test/fixture.h.1.<screen>.things, the bytes refview makes).
# SECONDS is how long 86Box runs: it is ended when A:\DONE.TXT is there, or
# after that.
#
# PROG is the program: GOLF (default), GOLFJR or GOLFVGA. VM is the 86Box
# machine copied (default ~/Vintage/IBM 5150 PC: a 4.77 MHz 8088 with CGA);
# VMSET, settings over the VM's in the rig's copy only: "Section|key =
# value" items separated by ';' (an empty value drops the key):
#   the PCjr with 128K:    VM="$HOME/Vintage/IBM 4860 PCjr" PROG=GOLFJR (or GOLF)
#   a Tandy 1000 SX:       VM="$HOME/Vintage/Tandy 1000" PROG=GOLFJR
#   an XT, an 8-bit VGA:   PROG=GOLFVGA VMSET='Machine|machine = ibmxt;
#                            Machine|mem_size = 640;Video|gfxcard = oti037c'
#   an 8 MHz 8086 and VGA: PROG=GOLFVGA VMSET='Machine|machine = pc2086;
#     Machine|cpu_family = 8086;Machine|cpu_speed = 8000000;Machine|mem_size = 640;
#     Video|gfxcard = internal;Input devices|keyboard_type =;
#     Floppy and CD-ROM drives|fdd_01_type = 525_2dd'
# BDIR: the programs' folder; BOOT: the DOS floppy copied (default the 5160
# VM's fn-dos21.img). SHOTS=N: 86Box on a private Xvnc display (XDISP,
# default :96; never the desktop's), the screen grabbed every N seconds
# into OUTDIR/shotNNN.png, and no early end.
#
# LIVE=1: live instead, a `make -f tools/msdos/build.mk STATS=1` program
# (build/msdos-stats): a private golfd (DEVSET, as tools/dosrig/rig.sh's)
# and a fujinet-pc on BoIP in a network namespace of their own, FUJINET.SYS
# on the VM's COM2 (PORT; the PCjr: PORT=1) at BAUD (9600; 86Box's port
# delivers faster than a real one); the game presses the host's button
# itself, plays by play_auto, and writes A:\STATS.TXT every 10 s: jiffies,
# passes that did not wait, resyncs, replies bad, never came, resent, reads
# lost, bytes the UART lost, bytes received, the phase, the hole. Never the
# production server.
set -euo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
SECS=$1
OUT=$(realpath -m "$2")
LIVE=${LIVE:-0}
RIG=$(realpath -m "${RIG:-$HERE/build/rig-86box}")
VM=${VM:-$HOME/Vintage/IBM 5150 PC}
BOOT=${BOOT:-$HOME/Vintage/IBM 5160 PCXT/fn-dos21.img}
PROG=${PROG:-GOLF}
prog=$(echo "$PROG" | tr A-Z a-z)
if [ "$LIVE" = 1 ]; then B=${BDIR:-$HERE/build/msdos-stats}; else B=${BDIR:-$HERE/build/msdos-stats-test}; fi
EXE=$(realpath "$B/$prog.exe")
MAP=${EXE%.exe}.map
VMSET=${VMSET:-}
SHOTS=${SHOTS:-}
XDISP=${XDISP:-:96}
BAUD=${BAUD:-9600}
BOIP=${BOIP:-1993}
PORT=${PORT:-2}
mkdir -p "$RIG" "$OUT"

# the floppy: DOS, the program run by AUTOEXEC.BAT; no FUJINET.SYS, or
# FUJINET.SYS on the serial port (LIVE)
cp "$BOOT" "$RIG/boot.img"
printf '@ECHO OFF\r\n%s\r\n' "$PROG" > "$RIG/autoexec.bat"
mcopy -o -i "$RIG/boot.img" "$RIG/autoexec.bat" ::AUTOEXEC.BAT
mcopy -o -i "$RIG/boot.img" "$EXE" "::$PROG.EXE"
mdel -i "$RIG/boot.img" ::LAG.TXT ::PROF.BIN ::STATS.TXT ::SCREEN.BIN ::DONE.TXT 2>/dev/null || true
rm -f "$OUT"/lag.txt "$OUT"/prof.bin "$OUT"/screen.bin "$OUT"/stats.txt "$OUT"/shot*.png
if [ "$LIVE" = 1 ]; then
    printf 'DEVICE=FUJINET.SYS FUJI_PORT=%s FUJI_BPS=%s\r\n' "$PORT" "$BAUD" > "$RIG/config.sys"
    mcopy -o -i "$RIG/boot.img" "$RIG/config.sys" ::CONFIG.SYS
    FNPC=${FNPC:-$HOME/Workspace/fujinet-pc-rs232/build/dist}
    rm -rf "$RIG/fn"; mkdir -p "$RIG/fn/SD/FujiNet"
    cp "$FNPC/fujinet" "$RIG/fn/"
    cp -a "$FNPC/data" "$RIG/fn/"
    python3 - "$FNPC/fnconfig.ini" "$RIG/fn/fnconfig.ini" "$BOIP" "$BAUD" <<'PY'
import re, sys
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
PY
    # the lobby's appkeys (creator 1, app 1): key 0 the name, key 14h the room
    printf '%s' "${NAME:-DOS}" > "$RIG/fn/SD/FujiNet/00010100.key"
    printf '%s' "tcp://127.0.0.1:9914/?table=${TABLE:-dev1}" > "$RIG/fn/SD/FujiNet/00010114.key"
    ( cd "$HERE/server" && go build -o "$RIG/golfd" ./cmd/golfd )
else
    mdel -i "$RIG/boot.img" ::CONFIG.SYS 2>/dev/null || true
fi

# the machine: the VM's settings, headless, our floppy
rm -rf "$RIG/vm"; mkdir -p "$RIG/vm"
[ -d "$VM/nvr" ] && cp -a "$VM/nvr" "$RIG/vm/"
CFG=$VM/86box.cfg; [ -f "$CFG" ] || CFG=$VM/86Box.cfg
python3 - "$CFG" "$RIG/vm/86box.cfg" "$RIG/boot.img" "$VMSET" "$BOIP" "$LIVE" <<'PY'
import re, sys
sets = {}
for item in sys.argv[4].split(";"):
    if "|" in item:
        sec_, kv = item.split("|", 1)
        k, _, v = kv.partition("=")
        sets.setdefault(sec_.strip(), {})[k.strip()] = v.strip()
out, sec = [], ""
lines = open(sys.argv[1]).read().splitlines()
seen = set()
for i, line in enumerate(lines):
    m = re.match(r"\[(.*)\]", line)
    if m:
        sec = m.group(1)
        seen.add(sec)
    # no disks but ours; no window's renderer, place or sound
    if line.startswith(("fdd_01_fn", "fdd_02_fn", "fdd_0", "vid_renderer", "hdd_", "hdc")) \
            and "history" not in line and "type" not in line:
        continue
    if sec.startswith("FujiNet (BoIP)") and line.startswith("port"):
        line = "port = " + sys.argv[5]
    # offline no FujiNet on a serial port: with none to connect to, the
    # PCjr's power-on test stops at ERROR D
    if sys.argv[6] != "1" and re.match(r"serial\d_(device|passthrough_enabled)", line):
        continue
    k = line.split("=")[0].strip()
    if not m and k in sets.get(sec, {}):
        v = sets[sec].pop(k)
        if not v:
            continue
        line = k + " = " + v
    out.append(line)
    if sec == "General" and m:
        out.append("vid_renderer = qt_software")
    if sec == "Floppy and CD-ROM drives" and m:
        out.append("fdd_01_fn = " + sys.argv[3])
    nxt = lines[i + 1] if i + 1 < len(lines) else "["
    if nxt.startswith("[") and sec in sets:              # the section's end: what it lacked
        out += [k2 + " = " + v2 for k2, v2 in sets.pop(sec).items() if v2]
if "Floppy and CD-ROM drives" not in seen:
    out += ["", "[Floppy and CD-ROM drives]", "fdd_01_fn = " + sys.argv[3]]
for sec_, kv in sets.items():                            # sections it lacked
    out += ["", "[" + sec_ + "]"] + [k2 + " = " + v2 for k2, v2 in kv.items() if v2]
open(sys.argv[2], "w").write("\n".join(out) + "\n")
PY

# 86Box for SECS seconds at most; offline it is ended once A:\DONE.TXT is
# on the floppy (looked for every 5 s; 86Box writes the image as DOS does)
box() {
    local xv= sh= pid n=0
    if [ -n "$SHOTS" ]; then
        if [ -e "/tmp/.X${XDISP#:}-lock" ]; then echo "display $XDISP is in use: XDISP=" >&2; return 1; fi
        mkdir -p /tmp/golf86
        Xvnc "$XDISP" -SecurityTypes None -geometry 1600x1300 -depth 24 -rfbunixpath /tmp/golf86/v.sock \
            -nolisten tcp > "$RIG/xvnc.log" 2>&1 &
        xv=$!
        sleep 1
        ( k=0; while sleep "$SHOTS"; do k=$((k + 1));
            import -display "$XDISP" -window root "$OUT/shot$(printf %03d $k).png" 2>/dev/null; done ) &
        sh=$!
        ( unset WAYLAND_DISPLAY
          DISPLAY=$XDISP QT_QPA_PLATFORM=xcb exec 86Box -N -P "$RIG/vm" > "$RIG/86box.log" 2>&1 ) &
    else
        ( unset WAYLAND_DISPLAY DISPLAY
          QT_QPA_PLATFORM=offscreen exec 86Box -N -P "$RIG/vm" > "$RIG/86box.log" 2>&1 ) &
    fi
    pid=$!
    while kill -0 $pid 2>/dev/null && [ $n -lt "$SECS" ]; do
        sleep 5; n=$((n + 5))
        if [ "$LIVE" != 1 ] && [ -z "$SHOTS" ] && mdir -i "$RIG/boot.img" ::DONE.TXT > /dev/null 2>&1; then break; fi
    done
    kill -KILL $pid 2>/dev/null || true
    wait $pid 2>/dev/null || true
    [ -n "$sh" ] && kill $sh 2>/dev/null || true
    [ -n "$xv" ] && kill $xv 2>/dev/null || true
    return 0
}

if [ "$LIVE" = 1 ]; then
    export RIG OUT SECS BOIP SHOTS XDISP LIVE
    export -f box
    DEVSET=${DEVSET-holes=3,bots=1,clock=0} unshare -rn bash -c '
        ip link set lo up
        "$RIG/golfd" -stream :9914 -seed 7 -devset "$DEVSET" > "$OUT/server.log" 2>&1 &
        srv=$!
        ( cd "$RIG/fn" && exec ./fujinet > "$OUT/fujinet.log" 2>&1 ) &
        fn=$!
        trap "kill $srv $fn 2>/dev/null; true" EXIT
        for i in $(seq 40); do ss -ltn | grep -q ":9914 " && ss -ltn | grep -q ":$BOIP " && break; sleep 0.25; done
        box
    '
    mtype -i "$RIG/boot.img" ::STATS.TXT > "$OUT/stats.txt" 2>/dev/null || echo "(no STATS.TXT)" > "$OUT/stats.txt"
    cat "$OUT/stats.txt"
    grep -a "seat\|hole\|round" "$OUT/server.log" | tail -5 || true
    exit 0
fi
box
mtype -i "$RIG/boot.img" ::LAG.TXT > "$OUT/lag.txt" 2>/dev/null || echo "(no LAG.TXT)" > "$OUT/lag.txt"
mcopy -o -i "$RIG/boot.img" ::PROF.BIN "$OUT/prof.bin" 2>/dev/null || true
mcopy -o -i "$RIG/boot.img" ::SCREEN.BIN "$OUT/screen.bin" 2>/dev/null || true
cat "$OUT/lag.txt"
# the screen's memory against the fixture's bytes: scene 1 with its things
if [ -f "$OUT/screen.bin" ]; then
    python3 - "$OUT/screen.bin" "$PROG" "$HERE/src/msdos/test/fixture.h.1" <<'PY'
import sys
d = open(sys.argv[1], "rb").read()
ver, n = {"GOLF": ("cga", 80), "GOLFJR": ("jr", 160), "GOLFVGA": ("vga", 320)}[sys.argv[2]]
def line(y):
    if ver == "cga":
        return ((y & 1) << 13) + (y >> 1) * 80
    if ver == "jr":
        return ((y & 3) << 13) + (y >> 2) * 160
    return y * 320
got = b"".join(d[line(y):line(y) + n] for y in range(8, 176))
want = open("%s.%s.things" % (sys.argv[3], ver), "rb").read()
diff = [i for i in range(len(want)) if i >= len(got) or got[i] != want[i]]
print("SCREEN %d of %d bytes differ from the fixture's (scene 1, its things)" % (len(diff), len(want)))
for i in diff[:4]:
    print("    row %d byte %d: %02x, the reference's %02x" % (i // n, i % n, got[i] if i < len(got) else -1, want[i]))
PY
fi
[ -f "$OUT/prof.bin" ] && python3 "$HERE/tools/dosrig/prof86.py" "$OUT/prof.bin" "$MAP" | head -${PROFN:-16}
exit 0
