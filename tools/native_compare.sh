#!/usr/bin/env bash
# tools/native_compare.sh: the attract demo and A-1's scripted drive on both renderers, for a
# frame-by-frame look at how complete native is; the dumps stay in work/runs/{std,nat}_{demo,mis}.
cd "$(dirname "$0")/.."
ninja -C build/linux > work/check-build.log 2>&1 || { tail -5 work/check-build.log; exit 1; }
for r in std nat; do
    [ $r = nat ] && export RECOMP_PB_BACKEND=native
    EVERY=120 tools/run.sh ${r}_demo 60 | cut -c1-50
    EVERY=120 TRACE= tools/mission_drive.sh ${r}_mis 90 | tail -1 | cut -c1-50
    for n in demo mis; do
        L=work/runs/${r}_$n/run.log
        echo "$r $n: fatal $(grep -c -i -e fatal -e segv $L); VUID $(grep -c VUID $L); $(grep '\[nvr\] flip' $L | tail -1 | cut -c1-120)"
    done
done
