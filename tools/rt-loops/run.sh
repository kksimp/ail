#!/usr/bin/env bash
# A runtime loop is never split because of where it stands (conc.par.2): a program whose own parallel loop has the
# line and column of the loop in the runtime that prints a list must still print the whole list in order.
# The position is computed from the runtime's files, so the test keeps lining up when they change.
set -euo pipefail
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
rt=compiler/rt/native
# The runtime is parsed as one text: prim.ail, an empty line, then core.ail.
local_line=$(awk '/^fn /{f = /^fn out_list_int\(/} f && /^    for i in 0\.\.n$/{print NR; exit}' $rt/core.ail)
if [ -z "$local_line" ]; then echo "rt-loops: the loop of out_list_int moved; update tools/rt-loops/run.sh"; exit 1; fi
line=$(($(wc -l <$rt/prim.ail) + 1 + local_line))
{
  printf 'fn work(i int) int\n    mut h := i\n    for k in 0..300\n        h = (h * 31 + k) %% 1000003\n    h\n\n'
  printf 'fn main()\n    xs := [i for i in 0..100000]\n    mut out := [0 for _ in 0..1000]\n'
  awk -v n=$((line - 10)) 'BEGIN { for (i = 0; i < n; i++) print "" }'
  printf '    for i in 0..1000\n        out[i] = work(i)\n    print(xs)\n    print(out[999] >= 0)\n'
} >"$tmp/pos.ail"
if [ "$(awk -v l="$line" 'NR == l' "$tmp/pos.ail")" != "    for i in 0..1000" ]; then
  echo "rt-loops: the generated loop is not on line $line"
  exit 1
fi
awk 'BEGIN { printf "["; for (i = 0; i < 100000; i++) printf "%s%d", (i ? ", " : ""), i; print "]"; print "true" }' >"$tmp/want"
./ail build "$tmp/pos.ail" -o "$tmp/pos"
AIL_THREADS=8 "$tmp/pos" >"$tmp/got"
if ! cmp -s "$tmp/got" "$tmp/want"; then
  echo "rt-loops: printed $(wc -c <"$tmp/got") bytes, wanted $(wc -c <"$tmp/want")"
  exit 1
fi
echo "rt-loops: GREEN"
