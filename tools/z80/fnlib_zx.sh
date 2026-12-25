#!/bin/sh
# fnlib_zx.sh REPO COMMIT OUT -- fujinet-lib for the ZX Spectrum's FujiNet
# card, built with zsdcc (the client's compiler) from a clean export of
# COMMIT of REPO (fujinet-lib): OUT/fujinet-zxspectrum.lib and its headers in
# OUT/include. As FujiBarrage builds it (its tools/z80/mkfnlib.sh,
# zxspectrum): common/*.c, the card's mailbox (bus/zxspectrum through
# bus/fujimail) and bus/fujiversal's appkeys and network, without <stdio.h>
# (debug only).
# OUT must be inside this repository: the container (tools/z80/z88dk) sees
# nothing else. -SO2, not -SO3: z88dk's -SO3 peephole rules miscompile
# (FujiBarrage, 2026-11-23).
set -e
repo=$1
commit=$2
out=$3
[ -n "$out" ] || { echo "usage: fnlib_zx.sh REPO COMMIT OUT" >&2; exit 1; }
rm -rf "$out"
mkdir -p "$out/export" "$out/src" "$out/obj"
git -C "$repo" archive "$commit" | tar -x -C "$out/export"
cp "$out"/export/common/*.c "$out"/export/bus/zxspectrum/* "$out"/export/bus/fujiversal/* \
    "$out"/export/bus/fujimail/* "$out/src/"
cp -r "$out/export/include" "$out/include"
cp "$out"/export/bus/zxspectrum/*.h "$out/include/"
rm -rf "$out/include/cc65"
sed -i -e '/#include <stdio.h>/d' "$out"/src/*.c
echo "$commit" > "$out/VERSION"
cmds=
objs=
for src in "$out"/src/*.c "$out"/src/*.s "$out"/src/*.asm; do
    [ -e "$src" ] || continue
    obj="$out/obj/$(basename "$src").o"
    objs="$objs $obj"
    cmds="$cmds zcc +zx -compiler=sdcc ${ZOPT:--SO2} -DBUILD_ZXSPECTRUM -I$out/include -I$out/src -c -o $obj $src || exit 1;"
done
"$(dirname "$0")/z88dk" sh -c "$cmds z80asm -x$out/fujinet-zxspectrum.lib $objs"
