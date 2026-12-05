#!/usr/bin/env bash
# Width and heap-layout measurements (alloc lane, 2026-12-05): List[int] vs List[i32] in AIL, and C models of
# adaptive width (bt.c) and object layout (tree.c). Run from the root of an ail checkout of this branch:
#   bash tools/perfbench/width/run.sh [RUNS]
set -u
RUNS=${1:-7}
D=$(cd "$(dirname "$0")" && pwd)
WORK=${WORK:-$HOME/alloc-width}; mkdir -p "$WORK/tmp"; export TMPDIR=$WORK/tmp
OUT=${OUT:-$WORK/width-$(uname -s | tr A-Z a-z)-$(uname -m).txt}
echo "tip $(git rev-parse --short HEAD)"
for p in w_int w_i32 bt_i32; do ./ail build "$D/$p.ail" -o "$WORK/$p" >/dev/null || echo "BUILD FAIL $p"; done
./ail build tools/perfbench/programs/binarytrees.ail -o "$WORK/bt_int" >/dev/null || echo "BUILD FAIL bt_int"
for v in W64 W32 AD ADV; do ${CC:-cc} -O2 -D$v -o "$WORK/c_$v" "$D/bt.c"; done
${CC:-cc} -O2 -DHDR=8 -o "$WORK/t_P64" "$D/tree.c"; ${CC:-cc} -O2 -DHDR=0 -o "$WORK/t_P64H0" "$D/tree.c"
if [ "$(uname -s)" = Linux ]; then
  ${CC:-cc} -O2 -DP32 -DHDR=8 -o "$WORK/t_P32" "$D/tree.c"; ${CC:-cc} -O2 -DP32 -DHDR=0 -o "$WORK/t_P32H0" "$D/tree.c"
fi
python3 - "$WORK" "$RUNS" "$OUT" <<'PY'
import os, sys, subprocess, time
W, R, OUT = sys.argv[1], int(sys.argv[2]), sys.argv[3]
J = [("bt-int", "bt_int 20"), ("bt-i32", "bt_i32 20"),
     ("chase-int", "w_int chase 16000000"), ("chase-i32", "w_i32 chase 16000000"),
     ("sum-int", "w_int sum 32000000"), ("sum-i32", "w_i32 sum 32000000"),
     ("walk-int", "w_int walk 16000000"), ("walk-i32", "w_i32 walk 16000000"),
     ("C-bt-64", "c_W64 20"), ("C-bt-32", "c_W32 20"), ("C-bt-adaptive", "c_AD 20"), ("C-bt-versioned", "c_ADV 20"),
     ("C-tree-P64", "t_P64 1 22"), ("C-tree-P64H0", "t_P64H0 1 22"), ("C-tree-P32", "t_P32 1 22"), ("C-tree-P32H0", "t_P32H0 1 22"),
     ("C-gather-P64", "t_P64 2 8000000"), ("C-gather-P64H0", "t_P64H0 2 8000000"), ("C-gather-P32", "t_P32 2 8000000"), ("C-gather-P32H0", "t_P32H0 2 8000000")]
J = [(l, c) for l, c in J if os.path.exists(f"{W}/{c.split()[0]}")]
best = {l: 1e9 for l, _ in J}; rss = {}
for r in range(R):
    for l, c in (J if r % 2 == 0 else J[::-1]):
        while os.getloadavg()[0] >= 3: time.sleep(10)
        a = c.split(); t = time.perf_counter()
        p = subprocess.Popen([f"{W}/{a[0]}"] + a[1:], stdout=subprocess.DEVNULL, env=dict(os.environ, AIL_THREADS="1"))
        _, st, ru = os.wait4(p.pid, 0)
        best[l] = min(best[l], time.perf_counter() - t)
        rss[l] = ru.ru_maxrss // (1024 * 1024 if sys.platform == "darwin" else 1024)
lines = [f"{l:16s} {best[l]:.3f} s  {rss[l]} MB" for l, _ in J]
print("\n".join(lines)); open(OUT, "w").write("\n".join(lines) + "\n"); print("wrote", OUT)
PY
