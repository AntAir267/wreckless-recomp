#!/usr/bin/env bash
# tools/run.sh NAME SECONDS [BIN] -- one headless bring-up run; log and frame
# dumps in work/runs/NAME. The title's runtime settings are main.c's
# defaults; extra RECOMP_* settings come from the caller's environment.
# WINDOW=1: in a window, not headless.
# SAVE=DIR: another save folder (and settings.toml) than work/save.
set -u
cd "$(dirname "$0")/.."
name=$1; secs=${2:-60}; bin=${3:-bin/wreckless}
out=work/runs/$name; rm -rf "$out"; mkdir -p "$out"
export RECOMP_WATCHDOG_SECS=${RECOMP_WATCHDOG_SECS:-$((secs + 60))}
export RECOMP_STUB_LOG=1 RECOMP_KERNEL_LOG_BUDGET=${RECOMP_KERNEL_LOG_BUDGET:-60}
# NODUMP=1: no frame dumps (each costs ~27 ms of GPU sync), for pacing measurements.
[ -n "${NODUMP:-}" ] || export RECOMP_FB_DUMP=$out/f RECOMP_FB_DUMP_FLIPS=${EVERY:-60}
# The game gets SIGTERM after SECS and 20 s to end (exit=124, as timeout says). One that does not end has its
# threads' stacks written to $out/stacks.txt, then SIGKILL (exit=137: the checks fail on it).
python3 - "$bin" "${SAVE:-work/save}" <<'PY' > "$out/run.log" 2>&1 &
import ctypes, os, sys
ctypes.CDLL(None).prctl(0x59616d61, ctypes.c_ulong(-1), 0, 0, 0)   # PR_SET_PTRACER, any: gdb may attach below
os.execvp(sys.argv[1], [sys.argv[1]] + ([] if os.environ.get('WINDOW') else ['--headless']) + ['--save-dir', sys.argv[2]])
PY
pid=$!; t0=$SECONDS; rc=
while kill -0 $pid 2>/dev/null && (( SECONDS - t0 < secs )); do sleep 0.5; done
if kill -TERM $pid 2>/dev/null; then
    rc=124; t1=$SECONDS
    while kill -0 $pid 2>/dev/null && (( SECONDS - t1 < 20 )); do sleep 0.25; done
    if kill -0 $pid 2>/dev/null; then
        timeout 60 gdb -p $pid -batch -ex 'thread apply all bt' > "$out/stacks.txt" 2>&1
        for t in /proc/$pid/task/*; do echo "$(cat $t/comm) $(cat $t/wchan 2>/dev/null) $(grep State $t/status)"; done >> "$out/stacks.txt"
        kill -KILL $pid; rc=137
    fi
    stop="SIGTERM: $([ $rc = 124 ] && echo "ended in $((SECONDS - t1)) s" || echo "still running after 20 s, killed (stacks.txt)")"
fi
wait $pid 2>/dev/null; w=$?; rc=${rc:-$w}
echo "[run.sh] ${stop:-ended by itself}" >> "$out/run.log"
echo "[run.sh] ended, exit $rc" >> "$out/run.log"   # dates the log to the end of the run (a frozen game logs nothing)
echo "exit=$rc lines=$(wc -l < "$out/run.log") dumps=$(ls "$out" | grep -c bmp)"
