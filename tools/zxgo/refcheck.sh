#!/usr/bin/env bash
# refcheck.sh [OUTDIR] -- the ZX Spectrum's picture held to the server's model
# (server/internal/zx), on the FujiNet Go Spectrum desktop's core: every scene
# of build/zx-scenes (make fixture-zx) fed to the client's decoder in pieces of
# any size, all that may be on it put there one thing after another; then the
# fixture's drive flown to its end, dumps of the screen on the way. 0 bytes of
# the screen different, and the ball where the reference player leaves it, is
# the gate. (make zxspectrum TEST=1 first.)
set -euo pipefail
cd "$(dirname "$0")/../.."
OUT=$(realpath -m "${1:-build/zx-refcheck}")
TAP=${TAP:-r2r/zxspectrum-test/golf.tap}
mkdir -p "$OUT"
sed "s#^scenes .*#scenes $PWD/build/zx-scenes#" tools/zxgo/steps/scenes.steps > "$OUT/scenes.steps"
export SERVER=no TAP
tools/zxgo/zxprobe.sh "$OUT/scenes" "$OUT/scenes.steps" | tail -n 1
/usr/bin/grep SCENES "$OUT/scenes/probe.txt"
read -r ballx bally size _ < build/zx-scenes/drive.end
sed "s#^expect zt_said+12 .*#expect zt_said+12 $((ballx & 255)) $((ballx >> 8)) $bally $size#" \
    tools/zxgo/steps/drive.steps > "$OUT/drive.steps"
tools/zxgo/zxprobe.sh "$OUT/drive" "$OUT/drive.steps" | tail -n 1
(cd server && go run ./cmd/zxcheck "$OUT/drive/golf.map" "$OUT"/drive/*.mem) | tail -n 1
