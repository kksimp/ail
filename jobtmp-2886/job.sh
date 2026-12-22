#!/bin/bash
# #2886: run from a kksimp/ail checkout on Linux: bash job.sh SHA [full]
# Changes nothing outside the checkout and /tmp; pushes nothing.
sha=$1; mode=${2:-quick}
git fetch -q origin claude/project-thread-f163am && [ -z "$(git status --porcelain -uno)" ] && git checkout -q --detach "$sha" || exit 1
echo "HEAD $(git rev-parse HEAD) on $(uname -srm)"
export AIL_FIX=0
o=$(mktemp -d)
echo "== opt_copy with main's compiler"
git checkout -q e2f012db -- compiler && rm -f compiler/mir/lower_optcopy.ail
./ail build tests/native/run/opt_copy.ail -o "$o/base" >"$o/base.log" 2>&1 && { "$o/base" >"$o/base.out" 2>&1; echo "exit $?"; diff tests/native/golden/opt_copy.out "$o/base.out"; } || { tail -40 "$o/base.log"; [ -f "$o/base.out" ] || echo "BASE BUILD FAILED"; }
git checkout -q HEAD -- compiler && git status --short | head
echo "== the branch"
/usr/bin/time -f "check compiler %es %MKB" ./ail check --no-tests compiler/main.ail 2>&1 | tail -40
./ail fmt --check $(git diff --name-only origin/main HEAD -- '*.ail') 2>&1 | head -150
for t in opt_copy steal_field map_get_alias else_fallback_copy move_else_last_use move_last_use own_arg_last_use; do
  ./ail build tests/native/run/$t.ail -o "$o/$t" >"$o/$t.log" 2>&1 || { echo "BUILD FAILED $t"; tail -40 "$o/$t.log"; continue; }
  "$o/$t" >"$o/$t.out" 2>"$o/$t.err"; echo "$t exit $?"; head -5 "$o/$t.err"
  diff tests/native/golden/$t.out "$o/$t.out" && echo "$t SAME AS GOLDEN"
done
/usr/bin/time -f "build compiler %es %MKB" ./ail build compiler/main.ail -o "$o/cc" 2>&1 | tail -5
[ "$mode" = full ] || exit 0
s="nativex@0/4 nativex@1/4 nativex@2/4 nativex@3/4 cases@0/4 cases@1/4 cases@2/4 cases@3/4 examples std native_misc net selfhost1 fmt golden api_card docs"
tools/gate/mac-gate.sh $s 2>&1 | tail -200
