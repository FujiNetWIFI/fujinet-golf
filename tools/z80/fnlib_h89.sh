#!/bin/sh
# fnlib_h89.sh REPO COMMIT OUT -- fujinet-lib for the Heathkit H89, built with zsdcc (the
# client's compiler) from a clean export of COMMIT of REPO (fujinet-lib): OUT/fujinet-h89.lib and
# its headers in OUT/include. As FujiBarrage builds it (its tools/z80/mkfnlib.sh, h89):
# common/*.c, bus/h89 and bus/fujiversal, without <stdio.h> (debug only), and with these fixes
# to the copies:
#   - fujiversal.h (and an older fuji_bus_call.c) has a static copy of common/fuji_field.c's
#     table, which the header declares extern (sccz80 lets it pass, zsdcc does not): it goes;
#   - network_open sends the URL with its NUL (NETWORK_OPEN_LEN is strlen + 1): the card runs the
#     firmware's rs232 code, which takes the string without a length and ran on into what its
#     buffer held before.
# The client has a fuji_bus_call of its own (src/h89/fbport.c), which never waits for ever.
# OUT must be inside this repository: the container (tools/z80/z88dk) sees nothing else.
# -SO2, not -SO3: z88dk's -SO3 peephole rules miscompile (FujiBarrage, 2026-11-23).
set -e
repo=$1
commit=$2
out=$3
[ -n "$out" ] || { echo "usage: fnlib_h89.sh REPO COMMIT OUT" >&2; exit 1; }
rm -rf "$out"
mkdir -p "$out/export" "$out/src" "$out/obj"
git -C "$repo" archive "$commit" | tar -x -C "$out/export"
cp "$out"/export/common/*.c "$out"/export/bus/h89/* "$out"/export/bus/fujiversal/* "$out/src/"
cp -r "$out/export/include" "$out/include"
rm -rf "$out/include/cc65"
sed -i '/^static const uint8_t fuji_field_numbytes_table\[\]/d' "$out/src/fujiversal.h"
[ -e "$out/src/fuji_bus_call.c" ] &&
    sed -i '/^static const uint8_t fuji_field_numbytes_table\[\]/d' "$out/src/fuji_bus_call.c"
sed -i 's/^#define NETWORK_OPEN_LEN strlen(devicespec)$/#define NETWORK_OPEN_LEN (strlen(devicespec) + 1)/' \
    "$out/include/fujinet-network.h"
grep -q 'strlen(devicespec) + 1' "$out/include/fujinet-network.h" || {
    echo "fnlib_h89.sh: NETWORK_OPEN_LEN not patched" >&2; exit 1; }
sed -i -e '/#include <stdio.h>/d' "$out"/src/*.c
echo "$commit" > "$out/VERSION"
cmds=
objs=
for c in "$out"/src/*.c "$out"/src/*.s; do
    [ -e "$c" ] || continue
    o="$out/obj/$(basename "$c").o"
    objs="$objs $o"
    cmds="$cmds zcc +cpm -compiler=sdcc ${ZOPT:--SO2} -DBUILD_H89 -D__H89__ -I$out/include -I$out/src -c -o $o $c || exit 1;"
done
"$(dirname "$0")/z88dk" sh -c "$cmds z80asm -x$out/fujinet-h89.lib $objs"
