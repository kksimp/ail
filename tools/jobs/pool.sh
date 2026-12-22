#!/bin/bash
# Pool and allocator jobs for ail issues 2640, 2660, 2732. Run from an ail checkout root:
#   pool.sh linux JOBSHA    main against claude/par-fifth-thread-2660 (timings only, its tests ran elsewhere)
#   pool.sh lists JOBSHA    main against claude/large-lists-2640, large lists made by 1, 2 and 4 tasks (timings only, any host)
#   pool.sh mac JOBSHA      main against claude/pool-wfe-2732
# Prints: ready-check, the par/task programs against their goldens, then interleaved timings (medians of 7 runs).
set -uo pipefail
MODE=${1:?linux, mac or lists}; JOB=${2:?sha of the job branch}
MAIN=e2f012db
case $MODE in linux) NEW=94699d39290e1e3d3940c80dda29044d22626612;; mac) NEW=377111ced414afe12355f9704e796027bcdc9dfe;; lists) NEW=621abb52f26e0c2d6fe067d9f3465e985fbb5899;; *) exit 2;; esac
W=$(mktemp -d "${TMPDIR:-/tmp}/pool.XXXXXX"); mkdir "$W/tmp"; export TMPDIR="$W/tmp"
trap 'for t in old new; do git worktree remove --force "$W/$t" 2>/dev/null; done; rm -rf "$W"' EXIT
git fetch -q origin main claude/par-fifth-thread-2660 claude/pool-wfe-2732 claude/large-lists-2640 claude/s3-pf-job || exit 1
git worktree add -q --detach "$W/old" "$MAIN" && git worktree add -q --detach "$W/new" "$NEW" || exit 1
for f in region lists; do git show "$JOB:tools/jobs/$f.ail" > "$W/$f.ail" || exit 1; done
echo "host $(uname -srm) old $MAIN new $NEW"
for t in old new; do
  (cd "$W/$t" && ./ail help >/dev/null) && [ -x "$W/$t/.native/ail" ] || { echo "CLI build failed: $t"; exit 1; }
  for f in region lists; do (cd "$W/$t" && ./ail build "$W/$f.ail" -o "$W/${f}_$t" --no-cache) || { echo "build failed: $t $f"; exit 1; }; done
done
if [ "$MODE" = mac ]; then
(cd "$W/new" && tools/gate/ready-check.sh "$MAIN")
cd "$W/new"; ok=0
lim() { perl -e 'alarm 120; exec @ARGV' "$@"; }
for f in tests/native/run/par_*.ail tests/native/run/task_*.ail tests/native/run/gc_par*.ail; do
  n=$(basename "$f" .ail); g=tests/native/golden/$n.out
  case $n in *trap*|*deadlock*) continue;; esac
  [ -f "$g" ] || continue
  ./ail build "$f" -o "$W/t" >/dev/null 2>"$W/err" || { echo "TEST BUILD FAILED $n: $(head -3 "$W/err")"; continue; }
  for i in 1 2 3 4 5; do
    lim "$W/t" >"$W/out" 2>"$W/err"; rc=$?
    if cmp -s "$W/out" "$g"; then ok=$((ok+1)); else echo "TEST DIFFERS $n run $i status $rc: $(head -3 "$W/err")"; fi
  done
done
echo "program runs equal to their goldens: $ok"
fi
if [ "$MODE" = linux ]; then
  (cd "$W/old" && ./ail build "$W/new/tests/native/run/par_thread_count.ail" -o "$W/count" >/dev/null 2>&1; echo "thread count test on old (false last = the bug shows): $("$W/count" | tr '\n' ' ')")
fi
calm() { while [ "$(uptime | sed 's/.*average[s]*: *//; s/[,.].*//')" -ge 3 ]; do echo "load >= 3, waiting"; sleep 30; done; }
med() { # each line of the runs has the same fields: print the median run by wall_ms
  awk '{for(i=1;i<=NF;i++) if($i=="wall_ms") print $(i+1), $0}' | sort -n | awk '{a[NR]=$0} END{print a[int((NR+1)/2)]}' | cut -d' ' -f2-; }
export AIL_THREADS=4
if [ "$MODE" = lists ]; then
  for r in 1 2 3; do for t in old new; do calm; echo "large lists, $t run $r:"; "$W/lists_$t"; done; done
  echo "POOL DONE"; exit 0
fi
# PARTS ITERS GAP REPS: long back-to-back regions, the workers asleep between regions, short regions with short and long gaps.
for c in "4 2000000 0 200" "4 1000000 2000000 150" "4 20000 5000 10000" "16 10000 20000 8000" "4 40000 200000 2000"; do
  calm; : > "$W/r.old"; : > "$W/r.new"
  for r in 1 2 3 4 5 6 7; do for t in old new; do "$W/region_$t" $c >> "$W/r.$t"; done; done
  for t in old new; do echo "region [$c] $t: $(med < "$W/r.$t")"; done
done
echo "POOL DONE"
