#!/usr/bin/env bash
# The low-pause collector's stress run (ADR 1541, section "Verification").
# Builds every collector, task and channel program of tests/native/run once per
# collector mode (`--gc default`, `--gc low-pause`; a CLI without `--gc` runs
# the default mode only and says so), then runs each against its golden in
# tests/native/golden with AIL_GC_VERIFY=snapshot, which re-marks the heap
# after every mark and fails on a reachable object left unmarked. Each program
# runs at the default thread count, at AIL_THREADS=1 and at twice the cores (a
# thread holding mark work then waits for a core), with the default heap
# goal and with AIL_GC_GROWTH=25 (a collection each time a quarter of the live
# bytes is allocated, so marks overlap more of the program). First it checks
# that the check works: AIL_GC_VERIFY=snapshot-drop must fail.
#
#   tools/stress/gc_lowpause.sh [PATTERN]     PATTERN: a grep -E over the
#                                              program names (default: all)
# Prints only failures and a summary; exit 1 on any failure. LIMIT=seconds per run (default 120).
set -u
cd "$(dirname "$0")/../.."
pat=${1:-.}
limit=${LIMIT:-120}
over=$(($(getconf _NPROCESSORS_ONLN) * 2))
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
fail=0
runs=0

progs=()
for f in tests/native/run/*.ail; do
  s=$(basename "$f" .ail)
  case "$s" in gc_* | task_* | chan_* | net_serve_gc | net_h2_mux | par_*) ;; *) continue ;; esac
  [ -f "tests/native/golden/$s.out" ] || continue
  echo "$s" | grep -Eq "$pat" || continue
  progs+=("$s")
done

modes=(default)
if ./ail build --gc low-pause tests/native/run/arith.ail -o "$tmp/probe" >/dev/null 2>&1; then
  modes+=(low-pause)
else
  echo "note: this CLI has no --gc; the low-pause mode is not run (ADR 1541, lane A)"
fi

# One run under a watchdog (no `timeout` on macOS). Sets $rc, output in $tmp/out.
run_one() { # exe stem
  local input=/dev/null
  [ -f "tests/native/run/$2.in" ] && input="tests/native/run/$2.in"
  mkdir -p "$tmp/scratch/d1/d2/d3"
  AIL_TEST_A="$tmp/scratch/a.txt" AIL_TEST_B="$tmp/scratch/b.txt" AIL_TEST_DIR="$tmp/scratch/d1" \
    AIL_TEST_MID="$tmp/scratch/d1/d2" AIL_TEST_DEEP="$tmp/scratch/d1/d2/d3" AIL_TEST_IN="$tmp/scratch/d1/f.txt" \
    "$1" <"$input" >"$tmp/out" 2>"$tmp/err" &
  local pid=$!
  (sleep "$limit"; kill -9 "$pid" 2>/dev/null) &
  local w=$!
  wait "$pid" 2>/dev/null
  rc=$?
  # SIGKILL: a watcher killed by SIGTERM before it has reset the traps it forked with
  # runs the EXIT trap and removes $tmp under the running script.
  kill -9 "$w" 2>/dev/null
  wait "$w" 2>/dev/null
  rm -rf "$tmp/scratch"
}

# The check must catch a missed object.
./ail build tests/native/run/gc_lowpause_lists.ail -o "$tmp/selftest" >/dev/null 2>&1 || { echo "build gc_lowpause_lists failed"; exit 2; }
AIL_GC_VERIFY=snapshot-drop run_one "$tmp/selftest" gc_lowpause_lists
if [ "$rc" != 70 ] || ! grep -q "gc verify snapshot: " "$tmp/err"; then
  echo "FAIL the snapshot check did not catch a dropped mark (exit $rc)"
  fail=$((fail + 1))
fi

# The log of the stops (ADR 1872): a line for each with AIL_GC_LOG=1, none without.
AIL_GC_LOG=1 run_one "$tmp/selftest" gc_lowpause_lists
if [ "$rc" != 0 ] || ! grep -q "^gc stop: .* took .* ms: " "$tmp/err"; then
  echo "FAIL AIL_GC_LOG=1 printed no stop (exit $rc)"
  fail=$((fail + 1))
fi
run_one "$tmp/selftest" gc_lowpause_lists
if grep -q "^gc stop: " "$tmp/err"; then
  echo "FAIL the log of the stops is on without AIL_GC_LOG"
  fail=$((fail + 1))
fi

for mode in "${modes[@]}"; do
  for s in "${progs[@]}"; do
    exe="$tmp/$s-$mode"
    if ! ./ail build --gc "$mode" "tests/native/run/$s.ail" -o "$exe" >"$tmp/build" 2>&1 \
      && ! { [ "$mode" = default ] && ./ail build "tests/native/run/$s.ail" -o "$exe" >"$tmp/build" 2>&1; }; then
      echo "FAIL build $s --gc $mode"; head -5 "$tmp/build"
      fail=$((fail + 1)); continue
    fi
    want_status=0
    [ -f "tests/native/golden/$s.status" ] && want_status=$(tr -d '[:space:]' <"tests/native/golden/$s.status")
    for threads in default 1 "$over"; do
      for growth in default 25; do
        if [ "$threads" = default ]; then unset AIL_THREADS; else export AIL_THREADS="$threads"; fi
        if [ "$growth" = 25 ]; then export AIL_GC_GROWTH=25; else unset AIL_GC_GROWTH; fi
        AIL_GC_VERIFY=snapshot run_one "$exe" "$s"
        runs=$((runs + 1))
        if [ "$rc" != "$want_status" ] || ! cmp -s "$tmp/out" "tests/native/golden/$s.out"; then
          echo "FAIL $s gc=$mode threads=$threads growth=$growth: exit $rc (want $want_status)"
          diff "tests/native/golden/$s.out" "$tmp/out" | head -5
          grep -m3 "gc verify" "$tmp/err"
          fail=$((fail + 1))
        fi
      done
    done
  done
done
unset AIL_THREADS AIL_GC_GROWTH
echo "gc_lowpause: ${#progs[@]} programs, modes: ${modes[*]}, $runs runs, $fail failed"
[ "$fail" = 0 ]
