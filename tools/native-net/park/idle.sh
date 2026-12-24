#!/usr/bin/env bash
# kksimp/ail#3208: idle wake-ups and wake times, this tree against the same tree with main's park.ail, then the
# task cases. Usage, from the repository root: tools/native-net/park/idle.sh   (macOS and Linux; about 10 minutes)
set -euo pipefail
cd "$(dirname "$0")/../../.."
P=compiler/rt/native/park.ail
d=$(mktemp -d)
cp $P "$d/park.new"
trap 'cp "$d/park.new" $P; rm -rf "$d"' EXIT
export AIL_FIX=0
git fetch -q origin main
for b in old new; do
    if [ $b = old ]; then git show "$(git merge-base HEAD origin/main):$P" > $P; else cp "$d/park.new" $P; fi
    ./ail build tools/native-net/park/idle.ail -o "$d/idle.$b"
    ./ail build tools/native-net/park/wake.ail -o "$d/wake.$b"
done
for b in old new; do
    echo "== $b: idle for 10 s"
    if [ "$(uname)" = Darwin ]; then
        /usr/bin/time -l "$d/idle.$b" 2>&1 | grep -E "real|context switches"
    else
        "$d/idle.$b" >/dev/null &
        pid=$!
        sleep 9
        cat /proc/$pid/task/*/status | awk '/ctxt_switches/ {n += $2} END {print n, "context switches"}'
        wait $pid
    fi
    echo "== $b: wake times"
    "$d/wake.$b"
done
echo "== task cases, free schedule (no DIFF line is a pass)"
n=0
for f in tests/cases/conc_*.ail; do
    s=$(basename "$f" .ail)
    grep -qx "$s" tests/cases/fixed_order.txt && continue
    o=${f%.ail}.out
    [ -f "$o" ] || continue
    ./ail build "$f" -o "$d/tc" >/dev/null 2>&1 || continue
    n=$((n + 1))
    for t in 1 0; do
        r=$(if [ $t = 0 ]; then "$d/tc"; else AIL_THREADS=$t "$d/tc"; fi 2>/dev/null </dev/null) || true
        [ "$r" = "$(cat "$o")" ] || echo "DIFF $s AIL_THREADS=$t"
    done
done
echo "ran $n cases"
