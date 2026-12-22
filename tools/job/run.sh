#!/usr/bin/env bash
# kksimp/ail#2895. From the repository root: bash tools/job/run.sh [time]
# Builds this tree's CLI, checks format and the compiler, runs the attention and mm32 programs against their goldens;
# with `time` it then times attend_full_f32 against attend_f32 at 1 and 12 threads. Last line: JOB GREEN or JOB RED (N).
set -u
code=ff48934d87302ccb7892f274ed0c5a330fbf9d12
cd "$(git rev-parse --show-toplevel)"
export AIL_FIX=0 AIL_CHECK_TESTS=0
git diff --quiet || { echo "JOB RED (the tree has local changes)"; exit 1; }
git diff --quiet "$code" HEAD -- . ':!tools/job' || { echo "JOB RED (not the code of $code)"; exit 1; }
fails=0
red() { fails=$((fails+1)); echo "RED $1"; }
t="$(mktemp -d)"; trap 'rm -rf "$t"' EXIT
echo "code $code on $(uname -sm)"
./ail help >"$t/build" 2>&1 || { tail -60 "$t/build"; echo "JOB RED (the CLI does not build)"; exit 1; }
# shellcheck disable=SC2046
./ail fmt $(git diff --name-only --diff-filter=AM e2f012db "$code" | grep '\.ail$') >"$t/f" 2>&1 || { red "fmt fails"; tail -20 "$t/f"; }
git diff --quiet || { red "fmt: patch below"; git diff; git checkout -q .; }
./ail check compiler >"$t/c" 2>&1 || { red "check compiler"; tail -40 "$t/c"; }
for vnni in 1 0; do
    for p in attend_full_f32 att32 att32f32 att32q8 att32t att32ml mm32_panels mm32_panels_at mm32_packed; do
        g="tests/native/golden/$p.out"
        [ -s "$g" ] || { red "$p has no golden"; continue; }
        if [ $vnni = 0 ]; then AIL_VNNI=0 ./ail run "tests/native/run/$p.ail" >"$t/o" 2>"$t/e"
        else ./ail run "tests/native/run/$p.ail" >"$t/o" 2>"$t/e"; fi
        s=$?
        cmp -s "$t/o" "$g" && [ $s = 0 ] || { red "$p (exit $s, vnni $vnni)"; diff "$g" "$t/o" | head -20; tail -40 "$t/e"; }
    done
done
if [ "${1:-}" = time ]; then
    ./ail build tools/job/attend_bench.ail -o "$t/bench" >"$t/o" 2>&1 || { red "the benchmark does not build"; tail -40 "$t/o"; }
    for n in 1 12; do
        echo "threads $n"
        AIL_THREADS=$n "$t/bench" >"$t/o" 2>"$t/e" || { red "the benchmark fails"; tail -20 "$t/e"; }
        cat "$t/o"
        [ "$(grep -c 'GFLOP/s$' "$t/o")" = 6 ] || red "the benchmark printed $(grep -c 'GFLOP/s$' "$t/o") of 6 lines"
    done
fi
[ $fails = 0 ] && echo "JOB GREEN" || echo "JOB RED ($fails)"
[ $fails = 0 ]
