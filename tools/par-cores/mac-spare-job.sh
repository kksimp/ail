#!/usr/bin/env bash
# Mac job for the spare pool (conc.par.28, ADR 1466): do the queries read 4 fast and 4 slow cores on an M2, does a
# task started after `task.spare(true)` give the default pool's results, and does a helper in the spare pool slow the
# main loop less than one that shares the main workers? Free, pushes nothing, ~2 minutes. Run when the Mac is quiet
# (no model run, load < 3).
# Usage: bash tools/par-cores/mac-spare-job.sh [BRANCH=claude/project-thread-keybzf] [REPO=~/ail] [RUNS=7]
# Last line: DONE.
BR=${1:-claude/project-thread-keybzf}; REPO=${2:-$HOME/ail}; RUNS=${3:-7}
W=$(mktemp -d); export TMPDIR=$W
cd "$REPO" || exit 2; git fetch -q origin 2>/dev/null
git worktree add -q --detach "$W/t" "origin/$BR" || exit 2
trap 'cd "$REPO"; git worktree remove --force "$W/t"; rm -rf "$W"' EXIT
cd "$W/t" || exit 2
echo "# spare mac job: $(git rev-parse HEAD), $(uname -sm) $(date -u +%FT%TZ), cores $(sysctl -n hw.ncpu), perf $(sysctl -n hw.perflevel0.logicalcpu 2>/dev/null), load $(sysctl -n vm.loadavg)"
pgrep -fl 'mlx|train' 2>/dev/null | head -3
unset AIL_THREADS AIL_PAR_CLASSES AIL_DETERMINISTIC AIL_SCHEDULE AIL_SPARE_THREADS AIL_SPARE_QOS
./ail build tools/par-cores/probes/spare.ail -o "$W/spare" >"$W/b.txt" 2>&1 || { grep -E 'error\[|-->' "$W/b.txt" | head; echo "build failed: spare"; echo DONE; exit 1; }
echo "=== spare probe (expect: topology true, spare 4, all true; the last line names no CPUs on macOS)"
"$W/spare"
echo "=== queries"
cat > "$W/q.ail" <<'P'
fn main()
    print("fast {task.cores_fast()} slow {task.cores_slow()} logical {task.cores_logical()} spare {task.spare_threads()} pool {task.threads()}")
P
./ail run "$W/q.ail"
./ail build tools/par-cores/probes/helper.ail -o "$W/helper" >"$W/b.txt" 2>&1 || { grep -E 'error\[|-->' "$W/b.txt" | head; echo "build failed: helper"; echo DONE; exit 1; }
ms() { python3 - "$@" <<'P'
import subprocess, sys, os
exe, runs, mode, env = sys.argv[1], int(sys.argv[2]), sys.argv[3], dict(os.environ)
for kv in sys.argv[4:]:
    k, v = kv.split("=", 1); env[k] = v
ts, hs = [], []
for _ in range(runs):
    r = subprocess.run([exe] + mode.split(","), env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    m = [l for l in r.stderr.splitlines() if l.startswith("loop ms ")]
    ts.append(float(m[0].split()[2]) if m else -1)
    hs.append(int(r.stdout.split("helper regions")[1]) if "helper regions" in r.stdout else 0)
ts.sort(); hs.sort()
print("main loop best %7.1f median %7.1f ms   helper regions median %d" % (ts[0], ts[len(ts) // 2], hs[len(hs) // 2]))
P
}
echo "=== helper beside the main loop (decode-shaped)"
printf "%-26s" "alone";            ms "$W/helper" "$RUNS" alone
printf "%-26s" "shared";           ms "$W/helper" "$RUNS" shared
printf "%-26s" "shared compute";   ms "$W/helper" "$RUNS" shared,compute
for n in 1 2 4; do
  printf "%-26s" "spare $n";         ms "$W/helper" "$RUNS" spare AIL_SPARE_THREADS=$n
  printf "%-26s" "spare $n compute"; ms "$W/helper" "$RUNS" spare,compute AIL_SPARE_THREADS=$n
done
printf "%-26s" "spare 4 qos9";      ms "$W/helper" "$RUNS" spare AIL_SPARE_QOS=9
echo DONE
