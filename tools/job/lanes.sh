#!/usr/bin/env bash
# One check of kksimp/ail#2862. From the repository root: bash tools/job/lanes.sh
# Prints failures, a fmt patch if one is needed, before and after timings, and a last line JOB GREEN or JOB RED (N).
set -u
cd "$(git rev-parse --show-toplevel)"
export AIL_FIX=0 AIL_CHECK_TESTS=0
fails=0
red() { fails=$((fails+1)); echo "RED $1"; }
t="$(mktemp -d)"; trap 'git worktree remove --force "$t/main" 2>/dev/null; rm -rf "$t"' EXIT
git fetch -q origin main
./ail help >"$t/o" 2>&1 || { echo "RED the CLI does not build"; tail -60 "$t/o"; echo "JOB RED (build)"; exit 1; }
src=$(git diff --name-only --diff-filter=AM "$(git merge-base origin/main HEAD)" HEAD | grep '\.ail$' | grep -v '^tools/job')
# shellcheck disable=SC2086
./ail fmt $src >/dev/null 2>&1 || red "fmt fails"
git diff --quiet || { red "fmt: patch below"; git diff; git checkout -q .; }
./ail check compiler >"$t/o" 2>&1 || { red "check compiler"; tail -40 "$t/o"; }
./ail check std/lane/lane.ail >"$t/o" 2>&1 || [ "$(grep ': error' "$t/o" | grep -cv mod.main.1)" = 0 ] || { red "check std.lane"; tail -20 "$t/o"; }
# A program run natively against its golden (output, and the exit status when one is given).
one() {
    ./ail run "$1" >"$t/o" 2>"$t/e"; s=$?
    want=0; [ -f "${2%.out}.status" ] && want=$(cat "${2%.out}.status")
    cmp -s "$t/o" "$2" && [ $s = "$want" ] || { red "$1 (exit $s)"; diff "$2" "$t/o" | head -20; tail -30 "$t/e"; }
}
for f in tests/native/run/*lane*.ail tests/native/run/*planes*.ail; do one "$f" "tests/native/golden/$(basename "${f%.ail}").out"; done
for f in tests/cases/std_lane.ail tests/cases/std_lane_minmax.ail tests/cases/f32_exp_lanes.ail examples/std_lane.ail; do
    [ -f "${f%.ail}.out" ] && one "$f" "${f%.ail}.out"
done
./ail run tests/native/run/lane_shift_trap.ail 2>&1 >/dev/null | head -4
./ail run tools/gate/asm.ail 2>&1 | tail -20 | tee "$t/o"; grep -q "ASM GREEN" "$t/o" || red asm
./ail explain --lanes tools/job/lane_bench.ail
# The issue's loops, before (origin/main, few passes: it is slow) and after.
if git worktree add -q --detach "$t/main" origin/main && (cd "$t/main" && ./ail build "$OLDPWD/tools/job/lane_bench.ail" -o "$t/before") >"$t/o" 2>&1; then
    echo "before:"; "$t/before" 300
else echo "no before timing"; tail -5 "$t/o"; fi
./ail build tools/job/lane_bench.ail -o "$t/after" >"$t/o" 2>&1 && { echo "after:"; "$t/after" 100000; } || { red bench; tail -20 "$t/o"; }
[ $fails = 0 ] && echo "JOB GREEN" || echo "JOB RED ($fails)"
[ $fails = 0 ]
