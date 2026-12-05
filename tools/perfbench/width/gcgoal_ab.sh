#!/usr/bin/env bash
# Alloc lane A/B (2026-12-05): heap goal counting unscanned bytes at 1/32 (branch claude/project-thread-58hmuf-gcgoal)
# against its base main. Every perfbench program that allocates, 1 thread, best of RUNS, wall and peak RSS.
# Usage from the root of any ail checkout: bash gcgoal_ab.sh [RUNS]
set -u
RUNS=${1:-7}
SRC=$(git rev-parse --show-toplevel)
WORK=${WORK:-$HOME/alloc-gcgoal}; mkdir -p "$WORK/bin" "$WORK/tmp"; export TMPDIR=$WORK/tmp
OUT=${OUT:-$WORK/gcgoal-$(uname -s | tr A-Z a-z)-$(uname -m).txt}
git -C "$SRC" fetch -q origin claude/project-thread-58hmuf-gcgoal
NEW=$(git -C "$SRC" rev-parse FETCH_HEAD); OLD=$(git -C "$SRC" rev-parse "$NEW~1")
for v in old:$OLD new:$NEW; do n=${v%%:*}; s=${v#*:}; w=$WORK/w-$n
  [ -d "$w" ] && git -C "$w" checkout -q --detach "$s" || git -C "$SRC" worktree add -q --detach "$w" "$s"
  echo "tip $n $(git -C "$w" rev-parse --short HEAD)"
done
P=$WORK/w-old/tools/perfbench
PROGS="programs/binarytrees:20 text/gcchurn: text/gcints: alloc/gc_heap: alloc/objs_par: programs/wordfreq:3000000 programs/fasta:2500000 programs/fannkuch:10 programs/regex_scan: programs/sieve: programs/collatz:"
for pa in $PROGS; do p=${pa%%:*}; b=$(basename $p)
  [ -f $P/$p.ail ] || continue
  for v in old new; do (cd $WORK/w-$v && ./ail build $P/$p.ail -o $WORK/bin/$b.$v >/dev/null) || echo "BUILD FAIL $b $v"; done
done
python3 - "$WORK" "$RUNS" "$OUT" $PROGS <<'PY'
import os, sys, subprocess, time
W, R, OUT = sys.argv[1], int(sys.argv[2]), sys.argv[3]
J = []
for pa in sys.argv[4:]:
    p, a = pa.split(':'); b = os.path.basename(p)
    if os.path.exists(f"{W}/bin/{b}.old") and os.path.exists(f"{W}/bin/{b}.new"): J.append((b, a.split()))
div = 1024 * 1024 if sys.platform == "darwin" else 1024
res = {}
for b, a in J:
    o = subprocess.run([f"{W}/bin/{b}.old"] + a, capture_output=True).stdout
    if subprocess.run([f"{W}/bin/{b}.new"] + a, capture_output=True).stdout != o: print("DIFF", b)
for r in range(R):
    for b, a in J:
        for v in (("old", "new") if r % 2 == 0 else ("new", "old")):
            while os.getloadavg()[0] >= 3: time.sleep(10)
            t = time.perf_counter()
            p = subprocess.Popen([f"{W}/bin/{b}.{v}"] + a, stdout=subprocess.DEVNULL, env=dict(os.environ, AIL_THREADS="1"))
            _, st, ru = os.wait4(p.pid, 0); d = time.perf_counter() - t
            k = (b, v); best, m = res.get(k, (1e9, 0)); res[k] = (min(best, d), max(m, ru.ru_maxrss // div))
L = ["| program | main s | new s | change | main MB | new MB |", "|---|---:|---:|---:|---:|---:|"]
for b, a in J:
    (to, mo), (tn, mn) = res[(b, "old")], res[(b, "new")]
    L.append(f"| {b} | {to:.3f} | {tn:.3f} | {(tn / to - 1) * 100:+.1f}% | {mo} | {mn} |")
print("\n".join(L)); open(OUT, "w").write("\n".join(L) + "\n"); print("wrote", OUT)
PY
