#!/bin/bash
# build.sh -- the ColecoVision client: src/coleco/golf.asm with src/tms9918
# and src/sn76489 -> r2r/coleco/golf.col (z88dk's z80asm, in the defoogi
# container unless it is installed: tools/z80/z88dk). From the top: make coleco.
#
#   TEST=1          r2r/coleco-test: with the offline test scenes (tools/tmssim)
#   SERVER=h:port   the server asked when the lobby named none (default: gen/server)
set -e
here=$(cd "$(dirname "$0")/../.." && pwd)
cd "$here"
if [ "${TEST:-}" = 1 ]; then
    OUT=build/coleco-test R2R=r2r/coleco-test DEF=-DTEST
else
    OUT=build/coleco R2R=r2r/coleco DEF=
fi
mkdir -p "$OUT" "$R2R" gen/coleco gen/tms
rm -f "$OUT"/golf_*.bin "$OUT"/golf.map         # (a section that is gone must not come back from an old build)
python3 -I tools/tms/mkart.py gfx/tms/font8.bin gfx/golfer.txt gen/tms/art.asm
python3 -I tools/tms/mksnd.py src/atari/sound.c gen/tms/snd.inc
python3 -I tools/coleco/mkfix.py src/test/tms/fixture.h gen/coleco/fixture.asm
SERVER=${SERVER:-$(cat gen/server 2>/dev/null || echo localhost:9914)}
printf 'defspec: defb   "N:TCP://%s/", 0\ndefurl: defb   "tcp://%s/?table=", 0\n' "$SERVER" "$SERVER" > gen/coleco/server.inc
( cd server && go run ./cmd/golfd -catalog "$here/$OUT/catalog.bin" )
python3 -I tools/coleco/mkcat.py "$OUT/catalog.bin" gen/coleco/cat.inc
tools/z80/z88dk z80asm -b -m -l -split-bin -Isrc/coleco -Isrc/tms9918 -Igen/coleco -Igen/tms $DEF \
    -o"$OUT/golf.bin" src/coleco/golf.asm src/tms9918/tms.asm src/tms9918/ttext.asm src/tms9918/tview.asm \
    src/tms9918/tspr.asm src/tms9918/tbar.asm gen/tms/art.asm src/sn76489/snd.asm src/coleco/ramend.asm </dev/null
rm -f src/coleco/*.o src/coleco/*.lis src/tms9918/*.o src/tms9918/*.lis src/sn76489/*.o src/sn76489/*.lis gen/tms/*.o gen/tms/*.lis
python3 -I tools/coleco/mkimage.py "$OUT/golf" "$R2R/golf.col"
