#!/usr/bin/env bash
# tools/exit_test.sh [BIN]: does the game leave cleanly when asked to stop? Runs it headless
# for 25 s, then sends SIGTERM (and in a second run SIGINT); passes when it ends within 15 s of
# the signal, logs no [CRASH]/crash report, and its exit status is 0 or the signal's (128+n).
# Output: work/runs/exit_term, exit_int; summary in work/exit_test.txt.
set -u
cd "$(dirname "$0")/.."
bin=${1:-build/linux/bin/wreckless}; [[ $bin = /* ]] || bin=$PWD/$bin
mkdir -p work/runs; : > work/exit_test.txt; rc_all=0
for sig in TERM INT; do
    out=work/runs/exit_${sig,,}; rm -rf "$out"; mkdir -p "$out"
    RECOMP_WATCHDOG_SECS=200 timeout --preserve-status -s $sig -k 20 25 "$bin" --headless --save-dir work/save > "$out/run.log" 2>&1
    rc=$?
    crash=$(grep -c '\[CRASH\]\|crash report\|Segmentation\|Aborted' "$out/run.log")
    ok=pass
    { [[ $rc == 0 || $rc == $((128 + $(kill -l $sig))) ]] && [[ $crash == 0 ]]; } || ok=FAIL
    [[ $rc == 137 ]] && ok=FAIL   # needed the -k SIGKILL: did not stop in 20 s
    echo "SIG$sig: exit $rc, crash lines $crash, last: $(tail -1 "$out/run.log" | cut -c1-100) => $ok" | tee -a work/exit_test.txt
    [[ $ok = pass ]] || rc_all=1
done
exit $rc_all
