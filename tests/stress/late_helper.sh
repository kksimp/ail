#!/bin/sh
# Forced proof for the mark helpers' late sweep claims (ADR 1774, correction of 2026-12-26).
#   tests/stress/late_helper.sh          both windows forced open: every run must give right results
#   tests/stress/late_helper.sh --old    the old lines put back: each window must give a failure
#                                        (the claim window fails one run in 4 to 15, so up to 200 runs)
# It works on a copy of compiler/ with sleeps inserted, and stops with an error when a place to
# change is not found, so it cannot pass by accident. Needs python3 and `./ail` built once
# (AIL_BIN names another binary). Not part of a gate suite: about five minutes.
set -eu
root=$(cd "$(dirname "$0")/../.." && pwd)
old=0
case "${1:-}" in
    "") ;;
    --old) old=1 ;;
    *) echo "usage: $0 [--old]" >&2; exit 2 ;;
esac
bin=${AIL_BIN:-$root/.native/ail}
[ -x "$bin" ] || { echo "late_helper: no $bin; run ./ail help first" >&2; exit 2; }
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
runs=30
# With the old lines a window stops at its first failure.
[ $old = 0 ] || runs=200

cat > "$tmp/churn.ail" <<'AIL'
struct Node
    name str
    items List[int]

fn make(i int) Node
    Node(name: "n{i}", items: [i, i + 1, i + 2, i + 3])

fn main()
    mut keep := List[Node]()
    for i in 0..300000
        keep.push(make(i))
    mut bad := 0
    for round in 0..400
        for j in 0..3000
            at := (round * 3000 + j * 97) % 300000
            keep[at] = make(at)
        mut junk := List[Node]()
        for j in 0..20000
            junk.push(make(j))
        for j in 0..300
            at := (round * 7 + j * 1009) % 300000
            n := keep[at]
            if n.name != "n{at}" or n.items[3] != at + 3
                bad += 1
    print("bad {bad}")
AIL

cat > "$tmp/inject.py" <<'PY'
import sys

tree, window, old = sys.argv[1], sys.argv[2], sys.argv[3] == "1"
HELP = tree + "/rt/native/gc_help.ail"
PAR = tree + "/rt/native/gc_par.ail"


def edit(path, was, now):
    text = open(path).read()
    if text.count(was) != 1:
        sys.exit("late_helper: %s: expected one place for %r, found %d" % (path, was, text.count(was)))
    open(path, "w").write(text.replace(was, now))


CLAIM = "        k := atomic_add(m + 8 * H_GSNEXT, 1)\n"
TOP = "        top_i := (hs(H_TOP) - hs(H_BASE)) / PAGE\n"
if old:
    edit(HELP, "    atomic_store(heap_state() + 8 * H_GSNEXT, GS_CHUNKS)\n", "")
    edit(PAR, TOP, "")
    edit(PAR, "    m := heap_state()\n    while true\n" + CLAIM,
         "    m := heap_state()\n" + TOP[4:] + "    while true\n" + CLAIM)

# The helpers start at the first mark, however short the pauses are.
edit(PAR, "GCH_MIN_PAUSE := 2000000\n", "GCH_MIN_PAUSE := 0\n")
if window == "claim":
    # A helper preempted before each claim, across the next collections.
    edit(PAR, "fn gc_sweep_work()\n", "fn gc_sweep_work()\n    gc_sweep_work_d(0)\n\nfn gc_sweep_work_d(d int)\n")
    edit(PAR, CLAIM, "        gch_inj_spin(d)\n" + CLAIM)
    edit(HELP, "        elif g == 3\n            gc_sweep_work()\n",
         "        elif g == 3\n            gc_sweep_work_d(100000000)\n")
else:
    # A helper late from the first mark, and a collector slow to open its first sweep.
    edit(HELP, "        seen = s\n", "        seen = s\n        gch_inj_spin(50000000)\n")
    edit(HELP, "    atomic_store(global(GC_REQ), 3)\n    atomic_store(m + 8 * H_GSNEXT, 0)\n",
         "    atomic_store(global(GC_REQ), 3)\n    gch_inj_spin(200000000)\n    atomic_store(m + 8 * H_GSNEXT, 0)\n")
with open(HELP, "a") as f:
    f.write("\nfn gch_inj_spin(ns int)\n    due := hg_now() + ns\n    while hg_now() < due\n        cpu_pause()\n")
PY

status=0
for window in claim first; do
    tree="$tmp/$window/compiler"
    mkdir -p "$tmp/$window"
    cp -R "$root/compiler" "$tree"
    python3 -I "$tmp/inject.py" "$tree" "$window" "$old"
    AIL_ROOT="$root" AIL_COMPILER="$tree" AIL_FIX=0 "$bin" build --no-cache "$tmp/churn.ail" -o "$tmp/$window/churn" > "$tmp/$window/build.log" 2>&1 ||
        { cat "$tmp/$window/build.log" >&2; exit 2; }
    failed=0
    i=0
    while [ $i -lt $runs ]; do
        i=$((i + 1))
        rc=0
        out=$(AIL_GC_GROWTH=25 "$tmp/$window/churn" 2>/dev/null) || rc=$?
        [ $rc = 0 ] && [ "$out" = "bad 0" ] || failed=$((failed + 1))
        [ $old = 0 ] || [ $failed = 0 ] || break
    done 2>/dev/null
    echo "late_helper: window $window: $failed of $i runs wrong"
    if [ $old = 0 ]; then
        [ $failed = 0 ] || status=1
    else
        [ $failed -gt 0 ] || status=1
    fi
done
[ $status = 0 ] && echo "late_helper: PASS" || echo "late_helper: FAIL"
exit $status
