#!/bin/bash
# Job for the Lyric Studio compiler fixes (kksimp/ail #2796 #2854 #2858 #2857 #2856 #2767), on ail-linux or Evas-PC WSL2.
#   job.sh new      each branch: its new test on main (must fail) and on the branch (must pass), then ready-check
#   job.sh suites   the merged batch: the suites the six changes touch
# optional-any is the trait object fix. LYRIC_ONLY="NAME ..." runs only those branches.
# From any ail clone. Prints a summary at the end; full logs are in $W/*.log.
set -u
W=${W:-$HOME/ail-lyric}; mkdir -p "$W/tmp"; export TMPDIR=$W/tmp AIL_FIX=0
MAIN=e2f012db6fb72efb8f328c5539a8079931e384f7
B="enum-mut-self select-signals check-all-modules builtin-name-clash module-hidden local-lists optional-any"
B=${LYRIC_ONLY:-$B}
git fetch -q origin main claude/lyric-batch $(for b in $B; do echo claude/lyric-$b; done) || exit 1
sum=$W/summary.txt; : > "$sum"
say() { echo "$*" | tee -a "$sum"; }
tree() { # NAME REV: a worktree with its CLI built
  [ -d "$W/$1" ] || git worktree add -q --detach "$W/$1" "$2"
  git -C "$W/$1" checkout -q --detach "$2"
  (cd "$W/$1" && ./ail run examples/hello.ail) >"$W/build-$1.log" 2>&1 || { say "BUILD FAILED $1"; head -40 "$W/build-$1.log"; return 1; }
  say "built $1 $(git -C "$W/$1" rev-parse --short HEAD)"
}
run_out() { # TREE FILE GOLDEN
  (cd "$W/$1" && timeout 120 ./ail run "$2") >"$W/o.txt" 2>"$W/e.txt"; rc=$?
  if [ $rc = 0 ] && diff "$3" "$W/o.txt" >"$W/d.txt"; then echo PASS; else echo "FAIL exit=$rc"; head -12 "$W/e.txt" "$W/d.txt" | sed 's/^/    /'; fi
}
run_rules() { # TREE DIR GOLDEN
  (cd "$W/$1" && timeout 120 ./ail check --json "$2") >"$W/o.txt" 2>&1
  grep -o '"rule":"[^"]*"' "$W/o.txt" | cut -d'"' -f4 >"$W/r.txt"
  if diff "$3" "$W/r.txt" >"$W/d.txt"; then echo PASS; else echo FAIL; head -12 "$W/d.txt" "$W/o.txt" | cut -c1-300 | sed 's/^/    /'; fi
  (cd "$W/$1" && ./ail check "$2" 2>&1 | head -24 | sed 's/^/    | /')
}
case ${1:-new} in
new)
  tree main $MAIN || exit 1
  for b in $B; do
    tree $b origin/claude/lyric-$b || continue
    t=$W/$b/tests
    for at in main $b; do
      say "== $b on $at"
      case $b in
        enum-mut-self)      run_out $at "$t/cases/generic_mut_self_enum.ail" "$t/cases/generic_mut_self_enum.out" ;;
        select-signals)     run_out $at "$t/native/run/select_sources.ail" "$t/native/run/select_sources.out" ;;
        check-all-modules)  run_rules $at "$t/cases/packages/check_unimported" "$t/cases/packages/check_unimported/expected.rules" ;;
        builtin-name-clash) run_out $at "$t/cases/packages/builtin_name_in_module" "$t/cases/packages/builtin_name_in_module/expected.out" ;;
        module-hidden)      run_rules $at "$t/cases/packages/module_field_hides" "$t/cases/packages/module_field_hides/expected.rules" ;;
        optional-any)       run_out $at "$t/cases/any_optional.ail" "$t/cases/any_optional.out" ;;
        local-lists)        run_out $at "$t/cases/fork_after_module_call.ail" "$t/cases/fork_after_module_call.out" ;;
      esac 2>&1 | tee -a "$sum"
    done
    (cd "$W/$b" && tools/gate/ready-check.sh; ./ail fmt --check $(git diff --name-only --diff-filter=AM $MAIN HEAD -- 'tests/*.ail' | grep -v packages); ./ail check compiler) 2>&1 | tail -30 | tee -a "$sum"
  done
  if [ -d "$W/select-signals" ]; then
    say "== select_sources 20 times"; n=0
    (cd "$W/select-signals" && ./ail build tests/native/run/select_sources.ail -o "$W/sel") && for i in $(seq 20); do timeout 60 "$W/sel" | cmp -s - "$W/select-signals/tests/native/run/select_sources.out" && n=$((n+1)); done
    say "$n of 20 passed"
  fi ;;
suites)
  tree batch origin/claude/lyric-batch || exit 1
  cd "$W/batch" && tools/gate/mac-gate.sh docs fmt std net sched misc cli agent_tools check_tests checkbench examples api_queries native_matrix@0/2 native_matrix@1/2 nativex@0/4 nativex@1/4 nativex@2/4 nativex@3/4 cases@0/4 cases@1/4 cases@2/4 cases@3/4 spec@0/4 spec@1/4 spec@2/4 spec@3/4 stress par_cores 2>&1 | tail -80 | tee -a "$sum" ;;
esac
echo "--- summary"; cat "$sum"
