#!/usr/bin/env bash
# mkrunner.sh -- a headless H89 whose FujiNet card answers at a real card's
# pace: build/rig-h89-pace/h89_session_run, for tools/h89rig/rig.sh PACE=1.
#
# fujinet-go-h89-desktop's card hands a reply's next byte over the moment the
# last is read. The real one (fujinet-firmware's PPIChannel::dataOut on the
# H89-ESP32 card) waits for the last byte to be taken by spinning for 2 ms,
# and after that looks only every 10 ms (a FreeRTOS tick at 100 Hz). A
# client that reads what waits and comes back a frame later gets a byte a
# frame from it: 60 bytes a second, and its replies time out (FujiBlast and
# FujiBarrage on a tester's H89, 2026-11-24). nsfast.asm's wait for the next
# byte of a reply once one has come is the cure; this is the model that
# shows the disease.
#
# The desktop's repository is not touched: its core is copied here and the
# copy's card changed (card-pace.py), then h89_session_run alone is built.
# With H89_CARD_ESP32_PACE set the copy paces; without it, it is the
# desktop's own. The FujiNet runtime is the desktop's build of it
# (FUJINET_LIB_DIR, which rig.sh sets).
#
# The copy's console port is changed too (uart-real.py; H89_UART_REAL, rig.sh
# UART=1): its 8250 interrupts when its transmitter empties and times a
# character by its divisor, and its terminal takes ESC r, as the real ones
# do. The desktop's 8250 does neither, so there the client's bytes leave
# only when it looks (three quarters of the line's speed), and never faster
# than 9600 baud.
set -euo pipefail
HERE=$(cd "$(dirname "$0")/../../.." && pwd)
SRC=${H89SIM_RIG:-$HOME/Workspace/fujinet-go-h89-desktop-main}
OUT=$HERE/build/rig-h89-pace
mkdir -p "$OUT/src"
# (what the core's build reads: not the frontends, the firmware or the disks)
for part in CMakeLists.txt cmake core data tools/help tools/roms/embed-roms.py LICENSE; do
    rm -rf "${OUT:?}/src/$part"
    mkdir -p "$(dirname "$OUT/src/$part")"
    cp -a "$SRC/$part" "$OUT/src/$part"
done
python3 "$HERE/tools/h89rig/pace/card-pace.py" "$OUT/src/core/machine/FujiNetCard.cpp"
python3 "$HERE/tools/h89rig/pace/uart-real.py" "$OUT/src/core"
cmake -S "$OUT/src" -B "$OUT/build" -DFRONTEND=none -DWITH_FUJINET=OFF -DCMAKE_BUILD_TYPE=Release > "$OUT/cmake.log" 2>&1 \
    || { tail -20 "$OUT/cmake.log"; exit 1; }
cmake --build "$OUT/build" --target h89_session_run -j 8 > "$OUT/build.log" 2>&1 || { tail -30 "$OUT/build.log"; exit 1; }
cp "$OUT/build/core/h89_session_run" "$OUT/h89_session_run"
echo "$OUT/h89_session_run"
