#!/usr/bin/env bash
# refcheck.sh adam|cv IMAGE MAP [OUTDIR] -- the offline gate for a TEST=1
# build of a TMS9918A client: each of the fixture's four scenes is shown
# and the picture memory held to the server's (tmscheck.py: 0 pixels is the
# gate), with the VDP timing guard at 0; then the fixture's drive is played
# to its end over scene 1.
set -u
HERE=$(cd "$(dirname "$0")/../.." && pwd)
KIND=$1 IMAGE=$2 MAP=$3
OUT=${4:-$HERE/build/refcheck-$KIND}
mkdir -p "$OUT"
rc=0
for n in 1 2 3 4; do
    sed "s/SCENE/$n/" "$HERE/tools/tmssim/scripts/scene.txt" > "$OUT/scene$n.txt"
    mkdir -p "$OUT/$n"
    g=$("$HERE/tools/tmssim/tmsrun" "$KIND" "$IMAGE" "$MAP" "$OUT/scene$n.txt" "$OUT/$n") || rc=1
    p=$(python3 "$HERE/tools/tmssim/tmscheck.py" "$OUT/$n/vram.bin" "$HERE/src/test/tms/fixture.h.$n.slots" $([ $n = 4 ] && echo map)) || rc=1
    echo "scene $n: $(echo "$p" | head -1); $(echo "$g" | grep guard)"
    echo "$p" | tail -n +2
done
cat > "$OUT/drive.txt" <<'EOS'
wait 90
poke _test_scene 17
until _test_done 2 3000
wait 10
shot drive.ppm
guard
EOS
g=$("$HERE/tools/tmssim/tmsrun" "$KIND" "$IMAGE" "$MAP" "$OUT/drive.txt" "$OUT") || rc=1
echo "the drive: played to its end; $(echo "$g" | grep guard)"
exit $rc
