#!/bin/bash
# Issue 2732: the energy a process uses while its pool workers wait between regions, main against claude/pool-wfe-2732.
# Mac only (Apple silicon), no root. Run from an ail checkout root:   energy.sh JOBSHA
set -uo pipefail
JOB=${1:?sha of the job branch}
OLD=e2f012db; NEW=377111ced414afe12355f9704e796027bcdc9dfe
W=$(mktemp -d "${TMPDIR:-/tmp}/energy.XXXXXX"); mkdir "$W/tmp"; export TMPDIR="$W/tmp"
trap 'for t in old new; do git worktree remove --force "$W/$t" 2>/dev/null; done; rm -rf "$W"' EXIT
git fetch -q origin main claude/pool-wfe-2732 claude/s3-pf-job || exit 1
git worktree add -q --detach "$W/old" "$OLD" && git worktree add -q --detach "$W/new" "$NEW" || exit 1
for f in region.ail energy.c; do git show "$JOB:tools/jobs/$f" > "$W/$f" || exit 1; done
cc -O2 -o "$W/energy" "$W/energy.c" || { echo "energy.c did not build"; exit 1; }
for t in old new; do
  (cd "$W/$t" && ./ail help >/dev/null && ./ail build "$W/region.ail" -o "$W/region_$t" --no-cache) || { echo "build failed: $t"; exit 1; }
done
export AIL_THREADS=4
# PARTS ITERS GAP REPS: gaps the workers wait through (about 0.9 ms, 0.09 ms, 0.02 ms), and one long region without gaps.
for c in "4 40000 200000 2000" "16 10000 20000 8000" "4 20000 5000 10000" "4 2000000 0 200"; do
  : > "$W/r.old"; : > "$W/r.new"
  for r in 1 2 3 4 5 6 7 8 9; do for t in old new; do "$W/energy" "$W/region_$t" $c >> "$W/r.$t" || echo "run failed: $t $c"; done; done
  for t in old new; do
    printf 'energy [%s] %s:' "$c" "$t"
    for k in 2 4 6 8 10; do n=$(awk -v k=$((k-1)) 'NR==1{print $k}' "$W/r.$t"); printf ' %s %s' "$n" "$(awk -v k=$k '{print $k}' "$W/r.$t" | sort -n | sed -n 5p)"; done; echo
  done
done
echo "ENERGY DONE"
