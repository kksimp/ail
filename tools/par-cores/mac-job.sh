#!/usr/bin/env bash
# Mac job for the par-cores lane (ADR 1428): is the default pool (the performance cores on Apple Silicon) the best
# worker count? Two probes: compute.ail (compute-bound, unequal iterations) and regions.ail (600 short memory-bound
# regions) and decode.ail (3380 regions of 128 small tasks, 20 tokens: its own loop time, the table build left out). For each: the default, AIL_THREADS 1/2/4/6/8, and AIL_PAR_CLASSES=1, and AIL_PAR_WIDE=0 (the P-core pool alone; the default now also uses the E cores for long regions, conc.par.27); best and
# median of RUNS runs in ms. Free, pushes nothing, ~2 minutes. Run when the Mac is quiet (no model run, load < 3).
# It also prints the pool cap the runtime chose, to show the default really is the performance cores.
# Usage: bash tools/par-cores/mac-job.sh [BRANCH=claude/project-thread-0h400m] [REPO=~/ail] [RUNS=7]
# Last line: DONE.
BR=${1:-claude/project-thread-0h400m}; REPO=${2:-$HOME/ail}; RUNS=${3:-7}
W=$(mktemp -d); export TMPDIR=$W
cd "$REPO" || exit 2; git fetch -q origin 2>/dev/null
git worktree add -q --detach "$W/t" "origin/$BR" || exit 2
trap 'cd "$REPO"; git worktree remove --force "$W/t"; rm -rf "$W"' EXIT
cd "$W/t" || exit 2
echo "# par-cores mac job: $(git rev-parse HEAD), $(uname -sm) $(date -u +%FT%TZ), cores $(sysctl -n hw.ncpu), perf $(sysctl -n hw.perflevel0.logicalcpu 2>/dev/null), load $(sysctl -n vm.loadavg)"
pgrep -fl 'mlx|train' 2>/dev/null | head -3
unset AIL_THREADS AIL_PAR_CLASSES AIL_DETERMINISTIC AIL_SCHEDULE
ms() { python3 - "$@" <<'P'
import subprocess, sys, time, os
exe, runs, env = sys.argv[1], int(sys.argv[2]), dict(os.environ)
for kv in sys.argv[3:]:
    k, v = kv.split("=", 1); env[k] = v
ts = []
for _ in range(runs):
    t = time.perf_counter(); r = subprocess.run([exe], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True); el = (time.perf_counter() - t) * 1000
    m = [l for l in r.stderr.splitlines() if l.startswith("loop ms ")]
    ts.append(float(m[0].split()[2]) if m else el)
ts.sort(); print("best %7.1f  median %7.1f" % (ts[0], ts[len(ts) // 2]))
P
}
echo "=== pool cap chosen with AIL_THREADS unset (4 expected on a 4+4 M2) and the hardware reads"
./ail build tools/par-cores/probes/threads.ail -o "$W/threads" >/dev/null 2>&1 && "$W/threads"
echo "hw.ncpu $(sysctl -n hw.ncpu) perflevel0 $(sysctl -n hw.perflevel0.logicalcpu) perflevel1 $(sysctl -n hw.perflevel1.logicalcpu 2>/dev/null)"
for p in compute regions decode; do
  ./ail build "tools/par-cores/probes/$p.ail" -o "$W/$p" >"$W/b.txt" 2>&1 || { grep -E 'error\[|-->' "$W/b.txt" | head; echo "build failed: $p"; continue; }
  echo "=== $p"; "$W/$p" | head -1
  AIL_PAR_LOG=1 "$W/$p" 2>&1 >/dev/null | head -1
  printf "%-22s" "default (wide)"; ms "$W/$p" "$RUNS"
  printf "%-22s" "AIL_PAR_WIDE=0"; ms "$W/$p" "$RUNS" AIL_PAR_WIDE=0
  printf "%-22s" "classes=1"; ms "$W/$p" "$RUNS" AIL_PAR_CLASSES=1
  printf "%-22s" "8 + classes=1"; ms "$W/$p" "$RUNS" AIL_THREADS=8 AIL_PAR_CLASSES=1
  for t in 1 2 4 6 8; do printf "%-22s" "AIL_THREADS=$t"; ms "$W/$p" "$RUNS" AIL_THREADS=$t; done
done
echo DONE
