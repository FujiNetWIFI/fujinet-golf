#!/bin/sh
# fnlib_sms.sh SRC OUT -- fujinet-lib for the Master System's FujiNet
# cartridge, built with zsdcc (the client's compiler) from SRC, a worktree of
# fujinet-lib-experimental's add-sms branch (unmerged): OUT/fujinet-sms.lib
# and its headers in OUT/include. As FujiBarrage builds it (its
# tools/z80/mkfnlib.sh): common/*.c and the cartridge's mailbox (bus/sms),
# without <stdio.h> (debug only). network_open sends the URL with its NUL:
# the firmware takes the string without a length. OUT must be inside this
# repository: the container (tools/z80/z88dk) sees nothing else.
set -e
src=$1
out=$2
[ -d "$src/bus/sms" ] || { echo "fnlib_sms.sh: no $src/bus/sms (fujinet-lib-experimental's add-sms branch)" >&2; exit 1; }
rm -rf "$out"
mkdir -p "$out/src" "$out/obj"
cp "$src"/common/*.c "$src"/bus/sms/* "$out/src/"
cp -r "$src/include" "$out/include"
( cd "$src" && git rev-parse --short HEAD ) > "$out/VERSION"
sed -i 's/^#define NETWORK_OPEN_LEN strlen(devicespec)$/#define NETWORK_OPEN_LEN (strlen(devicespec) + 1)/' \
    "$out/include/fujinet-network.h"
grep -q 'strlen(devicespec) + 1' "$out/include/fujinet-network.h" || {
    echo "fnlib_sms.sh: NETWORK_OPEN_LEN not patched" >&2; exit 1; }
sed -i -e '/#include <stdio.h>/d' "$out"/src/*.c
cmds=
objs=
for file in "$out"/src/*.c "$out"/src/*.s; do
    [ -e "$file" ] || continue
    obj="$out/obj/$(basename "$file").o"
    objs="$objs $obj"
    cmds="$cmds zcc +sms -compiler=sdcc ${ZOPT:--SO2} -DBUILD_SMS -I$out/include -I$out/src -c -o $obj $file || exit 1;"
done
"$(dirname "$0")/z88dk" sh -c "$cmds z80asm -x$out/fujinet-sms.lib $objs"
