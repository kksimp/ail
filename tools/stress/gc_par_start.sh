#!/usr/bin/env bash
# Stress for the worker-start deadlock (tests/native/run/gc_par_start.ail,
# gc_give_back.ail): builds each program once, then runs it many times at the
# default thread count and AIL_THREADS=2, each run under a timeout (no
# `timeout` on macOS, so a watcher kills it). Usage: tools/stress/gc_par_start.sh [RUNS]
set -u
cd "$(dirname "$0")/../.."
runs=${1:-50}
limit=${LIMIT:-60}
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
fail=0
for prog in gc_give_back gc_par_start; do
  ./ail build "tests/native/run/$prog.ail" -o "$tmp/$prog" >/dev/null 2>&1 || { echo "build $prog failed"; exit 2; }
done
run_one() { # name, extra args, env
  "$tmp/$1" ${2:-} >"$tmp/out" 2>&1 &
  pid=$!
  ( sleep "$limit"; kill -9 "$pid" 2>/dev/null ) & w=$!
  wait "$pid" 2>/dev/null; rc=$?
  # SIGKILL: a watcher killed by SIGTERM before it has reset the traps it forked with
  # runs the EXIT trap and removes $tmp under the running script.
  kill -9 "$w" 2>/dev/null; wait "$w" 2>/dev/null
  return $rc
}
for threads in default 2; do
  for ((i = 1; i <= runs; i++)); do
    for prog in gc_give_back gc_par_start; do
      arg=""
      [ "$prog" = gc_par_start ] && arg=$(( (i * 97003) % 1600000 ))
      if [ "$threads" = 2 ]; then export AIL_THREADS=2; else unset AIL_THREADS; fi
      if ! run_one "$prog" "$arg"; then
        echo "FAIL $prog threads=$threads run=$i arg=$arg (hang or error, rc=$?)"
        fail=$((fail + 1))
      fi
    done
  done
  echo "threads=$threads: $runs runs of each, failures so far $fail"
done
[ "$fail" = 0 ] && echo "all runs finished" || { echo "$fail failed"; exit 1; }
