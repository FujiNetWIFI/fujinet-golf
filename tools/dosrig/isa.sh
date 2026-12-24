#!/usr/bin/env bash
# isa.sh -- the client on the FujiNet card's ROM: no FUJINET.SYS and no
# serial port, so no wire of its own answers and every call is
# fujinet-lib's, waited on (src/msdos/fbnet.c: nt_blocking). The machine is
# the FujiNet Go MS-DOS desktop's core (86Box with the card in it, and the
# FujiNet itself in the same process), headless, in a network namespace of
# its own with a private golfd. Never the production server.
#
#   tools/dosrig/isa.sh SECONDS OUTDIR
#
# The program is a `make -f tools/msdos/build.mk STATS=1` one
# (build/msdos-stats; BDIR= another): it presses the host's button itself,
# plays by play_auto and writes A:\STATS.TXT every 10 s (src/msdos/stats.c:
# jiffies, passes that did not wait, resyncs, the link's counters, the
# phase, the hole), which is printed at the end with the screen as it was
# left (OUTDIR/screen.png). PROG: GOLF (default), GOLFJR or GOLFVGA.
# MACHINE: xt (default: an IBM XT, CGA; VGA for GOLFVGA) or pcjr (128K:
# the card's ROM keeps a block of its own where the sixteen colours' screen
# would be, so GOLFJR says so and runs GOLF there).
# DESKTOP: the desktop's build (default ~/Workspace/fujinet-go-msdos-desktop/
# build-kde); FNLIBSO: its FujiNet (default the installed one); DATA: its
# data folder (ROMs, the card's ROM, the FujiNet's data).
set -euo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
SECS=$1
OUT=$(realpath -m "$2")
RIG=$(realpath -m "${RIG:-$HERE/build/rig-isa}")
PROG=${PROG:-GOLF}
B=$(realpath "${BDIR:-$HERE/build/msdos-stats}")
MACHINE=${MACHINE:-xt}
DESKTOP=${DESKTOP:-$HOME/Workspace/fujinet-go-msdos-desktop/build-kde}
FNLIBSO=${FNLIBSO:-/usr/local/lib/fujinet-go-msdos/libfujinet.so}
DATA=${DATA:-$HOME/.local/share/fujinet-go-msdos}
BOOT=${BOOT:-$HOME/Vintage/IBM 5160 PCXT/fn-dos21.img}
DEVSET=${DEVSET-holes=3,bots=1,clock=0}
mkdir -p "$OUT"
rm -rf "$RIG"; mkdir -p "$RIG/fn/SD/FujiNet" "$RIG/vm"

# the floppy: DOS and the program; no CONFIG.SYS (the ROM is the driver)
cp "$BOOT" "$RIG/boot.img"
printf '@ECHO OFF\r\n%s\r\n' "$PROG" > "$RIG/autoexec.bat"
mcopy -o -i "$RIG/boot.img" "$RIG/autoexec.bat" ::AUTOEXEC.BAT
for f in golf golfjr golfvga; do        # (all three: one may hand over to another)
    mcopy -o -i "$RIG/boot.img" "$B/$f.exe" "::$(echo $f | tr a-z A-Z).EXE"
done
mdel -i "$RIG/boot.img" ::CONFIG.SYS ::STATS.TXT 2>/dev/null || true

# the FujiNet: the desktop's data, no hosts or mounts, the lobby's appkeys
cp -a "$DATA/fujinet/data" "$RIG/fn/"
python3 - "$DATA/fujinet/fnconfig.ini" "$RIG/fn/fnconfig.ini" <<'PY'
import re, sys
out, sec = [], ""
for line in open(sys.argv[1]).read().splitlines():
    m = re.match(r"\[(.*)\]", line)
    if m:
        sec = m.group(1)
    if sec in ("GoogleDrive", "S3", "OneDrive") or re.match(r"(Host|Mount)\d", sec):
        continue
    out.append(line)
open(sys.argv[2], "w").write("\n".join(out) + "\n")
PY
BOIP=$(sed -n '/^\[BOIP\]/,/^\[/s/^port=//p' "$RIG/fn/fnconfig.ini" | head -1)
printf '%s' "${NAME:-DOS}" > "$RIG/fn/SD/FujiNet/00010100.key"
printf '%s' "tcp://127.0.0.1:9914/?table=${TABLE:-dev1}" > "$RIG/fn/SD/FujiNet/00010114.key"
( cd "$HERE/server" && go build -o "$RIG/golfd" ./cmd/golfd )

case "$MACHINE" in
xt)   video=cga; [ "$PROG" = GOLFVGA ] && video=vga
      SETS=(--set Machine/machine=ibmxt86 --set Machine/cpu_family=8088 --set Machine/cpu_speed=4772728
            --set Machine/cpu_multi=1 --set Machine/mem_size=640 --set "IBM XT (1986)/bios=ibm5160_050986"
            --set Video/gfxcard=$video --set "Input devices/keyboard_type=keyboard_pc_xt") ;;
pcjr) SETS=(--set Machine/machine=ibmpcjr --set Machine/cpu_family=8088 --set Machine/cpu_speed=4772728
            --set Machine/cpu_multi=1 --set Machine/mem_size=128 --set Video/gfxcard=internal) ;;
*)    echo "MACHINE=xt or pcjr" >&2; exit 2 ;;
esac
SETS+=(--set "Input devices/joystick_type=none" --set "Floppy and CD-ROM drives/fdd_02_type=none"
       --set "Other peripherals/isarom0_type=fujinet_isa" --set "FujiNet ISA #1/base=02C0"
       --set "FujiNet ISA #1/bios_addr=CC000" --set "FujiNet ISA #1/fd4=0"
       --set "FujiNet ISA #1/rom_file=$DATA/86box/roms/network/fujinet/fujiisa.rom"
       --set "FujiNet ISA #1/host=127.0.0.1" --set "FujiNet ISA #1/port=$BOIP")

export RIG OUT SECS DEVSET DESKTOP FNLIBSO DATA
printf '%s\0' "${SETS[@]}" > "$RIG/sets"
unshare -rn bash -c '
    ip link set lo up
    "$RIG/golfd" -stream :9914 -seed 7 -devset "$DEVSET" > "$OUT/server.log" 2>&1 &
    srv=$!
    trap "kill $srv 2>/dev/null; true" EXIT
    for i in $(seq 40); do ss -ltn | grep -q ":9914 " && break; sleep 0.25; done
    mapfile -d "" -t sets < "$RIG/sets"
    env -u WAYLAND_DISPLAY -u DISPLAY QT_QPA_PLATFORM=offscreen SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
        "$DESKTOP/core/msdos_headless" --vm "$RIG/vm" --rom-dir "$DATA/roms" "${sets[@]}" \
        --floppy "$RIG/boot.img" --seconds "$SECS" --ppm "$OUT/screen.ppm" --screen-text \
        --fujinet "$FNLIBSO" --fujinet-root "$RIG/fn" > "$OUT/headless.log" 2>&1 || echo "msdos_headless: $?" >> "$OUT/headless.log"
'
[ -f "$OUT/screen.ppm" ] && magick "$OUT/screen.ppm" "$OUT/screen.png" && rm -f "$OUT/screen.ppm"
echo "--- the server"
cat "$OUT/server.log"
echo "--- A:\\STATS.TXT (jiffies, late passes, resyncs, bad, lost, resent, reads lost, UART lost, bytes, phase, hole)"
mtype -i "$RIG/boot.img" ::STATS.TXT 2>/dev/null || echo "(no STATS.TXT: the program did not get that far; see $OUT/headless.log)"
