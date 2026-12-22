#!/bin/bash
# #2596 and #2847 on top of #2886: bash job2.sh SHA, in a clean kksimp/ail checkout on Linux. Pushes nothing.
d=$(cd "$(dirname "$0")" && pwd); sha=$1; o=$(mktemp -d)
git fetch -q origin claude/project-thread-f163am && [ -z "$(git status --porcelain -uno)" ] && git checkout -q --detach "$sha" || exit 1
export AIL_FIX=0
m() { for p in unwrap pop; do ./ail build "$d/$p.ail" -o "$o/$p$1" 2>&1 | tail -20
  for i in 1 2 3; do /usr/bin/time -f "$p $1 %es" "$o/$p$1"; done; done; }
m before
git apply "$d/letelse.patch" || exit 1
./ail check --no-tests compiler/main.ail 2>&1 | grep -v warning | tail -20
./ail fmt --check compiler/mir/lower_letelse.ail compiler/mir/lower.ail tests/native/run/let_else_no_copy.ail 2>&1 | head -60
for t in let_else_no_copy opt_copy steal_field move_else_last_use move_last_use own_arg_last_use map_get_alias else_fallback_copy; do
  ./ail build tests/native/run/$t.ail -o "$o/$t" >"$o/$t.log" 2>&1 || { echo "BUILD FAILED $t"; tail -40 "$o/$t.log"; continue; }
  "$o/$t" >"$o/$t.out" 2>&1; echo "$t exit $?"; diff tests/native/golden/$t.out "$o/$t.out" && echo "$t SAME AS GOLDEN"
done
m after
git checkout -q HEAD -- compiler tests
rm -f compiler/mir/lower_letelse.ail tests/native/run/let_else_no_copy.ail tests/native/golden/let_else_no_copy.out
git status --short | head
