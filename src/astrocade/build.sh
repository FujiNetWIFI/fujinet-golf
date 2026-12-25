#!/usr/bin/env bash
# build.sh -- FujiNet Golf for the Bally Astrocade: a protocol 2 (APPBANK)
# image -- the 8K window (page 0, the resident half, the mailbox clear and
# claimed) and NPAGES-2 more pages of 4K (golf.asm). FujiBarrage's
# src/astrocade/build.sh, for this tree.
#
#   src/astrocade/build.sh              r2r/astrocade/golf.bin
#   TEST=1                              r2r/astrocade-test/golf.bin: with the offline
#                                       test scenes (tools/astrosim/refcheck.py)
#   OUT=dir R2R=dir                     where the objects and the image go
#   SERVER=host:port                    the server asked when the lobby named none
#                                       (default: gen/server, else localhost:9914)
#   SHIFT=-1|1 BUSY=1                   the timing rig's builds (tools/astro/timing.sh):
#                                       every interrupt of the play screen a scanline
#                                       early or late, a main loop that does not halt
#
# Needs zmac 1.3's source (~/Workspace/zmac-1.3, or ZMACSRC=): zmac holds
# 2000 symbols and this program will have more, so the build makes its own
# copy with a bigger table (build/zmac/zmac).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
TEST="${TEST:-0}"
if [ "$TEST" = 1 ]; then
    OUT="${OUT:-$ROOT/build/astrocade-test}"
    R2R="${R2R:-$ROOT/r2r/astrocade-test}"
else
    OUT="${OUT:-$ROOT/build/astrocade}"
    R2R="${R2R:-$ROOT/r2r/astrocade}"
fi
TOOLS="$ROOT/tools/astro"
mkdir -p "$OUT" "$R2R"
OUT="$(cd "$OUT" && pwd)"

ZMAC="${ZMAC:-$ROOT/build/zmac/zmac}"
if [ ! -x "$ZMAC" ]; then
    src=""
    for dir in "${ZMACSRC:-}" "$HOME/Workspace/zmac-1.3" "$HOME/Workspace/fujinet-firmware/pico/astrocade/tools/zmac"; do
        if [ -n "$dir" ] && [ -f "$dir/zmac.c" ] && [ -f "$dir/mio.c" ]; then src="$dir"; break; fi
        if [ -n "$dir" ] && [ -f "$dir/src/zmac.c" ]; then src="$dir/src"; break; fi
    done
    [ -n "$src" ] || { echo "build.sh: no zmac 1.3 source; set ZMACSRC=" >&2; exit 1; }
    mkdir -p "$ROOT/build/zmac/src"
    cp "$src"/*.c "$src"/*.h "$ROOT/build/zmac/src/"
    sed -i 's/^#define ITEMTABLESIZE.*/#define ITEMTABLESIZE 16000/' "$ROOT/build/zmac/src/zmac.c"
    (cd "$ROOT/build/zmac/src" && gcc -O -w -o ../zmac zmac.c mio.c getoptn.c)
fi

python3 "$TOOLS/mkproto.py" "$ROOT/src/proto.h" "$OUT/proto.inc"
( cd "$ROOT/server" && go run ./cmd/astrogen -client "$OUT" &&   # layout.inc, look.inc, font46.inc
  go run ./cmd/astrogen -fixture "$OUT" -course courses/sio-springs.json -hole 2 >/dev/null )   # fixture.inc, what it becomes

printf 'SHIFT   EQU     %d\nBUSY    EQU     %d\nTEST    EQU     %d\n' "${SHIFT:-0}" "${BUSY:-0}" "$TEST" > "$OUT/rig.inc"
( cd "$ROOT/server" && go run ./cmd/golfd -catalog "$OUT/catalog.bin" )
python3 "$TOOLS/mkcat.py" "$OUT/catalog.bin" "$OUT/cat.inc"
python3 "$TOOLS/mksnd.py" "$OUT/snd.inc"
SERVER=${SERVER:-$(cat "$ROOT/gen/server" 2>/dev/null || echo localhost:9914)}
printf 'DEFSPEC: DB      "N:TCP://%s/",0\nDEFURL:  DB      "tcp://%s/?table=",0\n' "$SERVER" "$SERVER" > "$OUT/server.inc"
ln -sfn "$HERE" "$OUT/srcdir"
(cd "$OUT" && "$ZMAC" -o golf.raw -x golf.lst srcdir/golf.asm)
if grep -q "^[0-9]* errors" "$OUT/golf.lst" && ! grep -q "^0 errors" "$OUT/golf.lst"; then
    grep -B2 -A2 "^[A-Za-z] " "$OUT/golf.lst" | head -40 >&2
    echo "build.sh: zmac reported errors (see $OUT/golf.lst)" >&2
    exit 1
fi

# the image: 8K + (NPAGES-2) x 4K (page 1 is the window's high half)
npages=$(( $(sed -n 's/^NPAGES *EQU *\([0-9]*\)+TEST.*/\1/p' "$HERE/src/pages.inc") + TEST ))
IMAGE=$((8192 + (npages - 2) * 4096))
size=$(wc -c < "$OUT/golf.raw")
if [ "$size" -gt "$IMAGE" ]; then
    echo "build.sh: the assembly is $size bytes, over the $IMAGE image" >&2
    exit 1
fi
{
    cat "$OUT/golf.raw"
    head -c $((IMAGE - size)) /dev/zero
} > "$R2R/golf.bin"
printf 'FUJI' | dd of="$R2R/golf.bin" bs=1 seek=$((0x1CFC)) conv=notrunc status=none
python3 "$TOOLS/checkrom.py" --banked "$R2R/golf.bin"
python3 "$TOOLS/checksize.py" "$OUT/golf.lst"
python3 "$TOOLS/checkcalls.py" "$OUT/golf.lst"
echo "build.sh: $R2R/golf.bin, $IMAGE bytes"
