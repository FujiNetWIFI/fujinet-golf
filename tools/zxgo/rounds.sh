#!/usr/bin/env bash
# rounds.sh OUTDIR -- whole rounds of three holes on the FujiNet Go Spectrum
# desktop's core, side by side (steps/auto.steps, a RIG=1 tape): on every
# model, and on the 48K through each of tools/rigs' bad links: the first
# frame lost, a byte garbled, the link cut, held up, an internet 100 ms away.
# Each must play to the last card with every dumped screen the model's
# (server/cmd/zxcheck), and only the garbled, cut and held links may RESYNC.
set -uo pipefail
cd "$(dirname "$0")/../.."
OUT=$(realpath -m "${1:?OUTDIR}")
mkdir -p "$OUT"
(cd server && go build -o ../build/zxcheck ./cmd/zxcheck)
far='tcp://127.0.0.1:9924/?table=dev1'
rigs=$PWD/tools/rigs
export DEVSET=holes=3,bots=1
run() { local name=$1 steps=$2; shift 2; env "$@" tools/zxgo/zxprobe.sh "$OUT/$name" "$steps" > "$OUT/$name.txt" 2>&1; }
auto=tools/zxgo/steps/auto.steps
run plain $auto &
run drop $auto ROOM="$far" EXTRA="python3 $rigs/dropproxy.py 9924 9914" &
run garble $auto ROOM="$far" EXTRA="python3 $rigs/garbleproxy.py 9924 9914 31" &
run cut $auto ROOM="$far" EXTRA="python3 $rigs/cutproxy.py 9924 9914 24 connect" &
run stall $auto ROOM="$far" EXTRA="python3 $rigs/stallproxy.py 9924 9914 15 9" &
run slow $auto NETEM="delay 100ms 20ms" &
for model in plus 128k plus2 plus2a plus3; do
    sed "s/^model 48k/model $model/" $auto > "$OUT/auto-$model.steps"
    run "$model" "$OUT/auto-$model.steps" &
done
wait
bad=0
for name in plain drop garble cut stall slow plus 128k plus2 plus2a plus3; do
    printf '%-7s' "$name"
    tail -n 1 "$OUT/$name.txt" | cut -c10- | tr '\n' ' '
    /usr/bin/grep -hoE 'net_resyncs: .*|net_why: .*|FRAMES .*|FAIL.*' "$OUT/$name/probe.txt" | tr '\n' ' '
    sum=$(build/zxcheck "$OUT/$name/golf.map" "$OUT/$name"/*.mem | tail -n 1)
    echo "$sum"
    [ "$(tail -n 1 "$OUT/$name/probe.txt" | cut -c10-)" = PASS ] && [[ $sum == *": 0 bytes wrong" ]] || bad=1
done
exit $bad
