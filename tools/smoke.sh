#!/usr/bin/env bash
# tools/smoke.sh [SECS]: the short headless smoke route (`t7 cross-check`'s `smoke` line in
# .t7-needs). Builds against the AntBox at antbox-candidate/ when there is one (where
# cross-check puts the candidate), else ../antbox, into build/smoke; runs the game
# headless for SECS (default 60) with no input (title, then the attract demo) and passes when
# it is still running at the end, drew with Vulkan, dumped frames, and logged no crash.
# It builds the generated code as it is: a release that changes the translator needs a regen first.
set -u
cd "$(dirname "$0")/.."
secs=${1:-60}
tk=$PWD/../antbox; [ -e antbox-candidate/CMakeLists.txt ] && tk=$PWD/antbox-candidate
mkdir -p work
# A cross-check runs from a scratch copy with no game files: use the game where it really
# lives, the folder above the game's own folder in .t7-needs's `path` line.
xbe=$(sed -n 's/^path \(.*default\.xbe\).*/\1/p' .t7-needs 2>/dev/null | head -1 | sed 's/ *$//'); xbe=${xbe/#\~/$HOME}
real=$(dirname "$(dirname "$xbe")")
if [ -n "$xbe" ] && [ -d "$real" ] && [ ! -e game ]; then ln -s "$real" game; fi
if [ ! -f build/smoke/build.ninja ] || ! grep -qx "XBOXRECOMP_DIR:PATH=$tk" build/smoke/CMakeCache.txt 2>/dev/null; then
    cmake -S . -B build/smoke -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
          -DCMAKE_C_COMPILER=clang-20 -DCMAKE_CXX_COMPILER=clang++-20 \
          -DCMAKE_EXE_LINKER_FLAGS=--ld-path=/usr/lib/llvm-20/bin/ld.lld \
          -DXBOXRECOMP_DIR="$tk" -DWR_BIN_DIR="$PWD/build/smoke/bin" \
          > work/smoke-configure.log 2>&1 || { tail -20 work/smoke-configure.log; echo "smoke: configure failed"; exit 1; }
fi
ninja -C build/smoke ${T7_JOBS:+-j"$T7_JOBS"} > work/smoke-build.log 2>&1 \
    || { tail -20 work/smoke-build.log; echo "smoke: build failed"; exit 1; }
EVERY=60 tools/run.sh smoke "$secs" build/smoke/bin/wreckless | tee work/smoke-run.txt
log=work/runs/smoke/run.log
rc=$(sed -n 's/^exit=\([0-9]*\).*/\1/p' work/smoke-run.txt)
dumps=$(ls work/runs/smoke | grep -c bmp)
[[ $rc == 124 ]] || { tail -20 "$log"; echo "smoke: the game ended early (exit $rc)"; exit 1; }
grep -q '\[CRASH\]' "$log" && { grep -m3 '\[CRASH\]' "$log"; echo "smoke: crash logged"; exit 1; }
grep -q '\[vulkan\] device up' "$log" || { echo "smoke: no Vulkan device (CPU rasteriser)"; exit 1; }
(( dumps >= 10 )) || { echo "smoke: only $dumps frames in ${secs}s"; exit 1; }
echo "smoke: PASS ($dumps frames in ${secs}s, toolkit $(git -C "$tk" rev-parse --short HEAD 2>/dev/null || echo '?'))"
