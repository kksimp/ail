#!/usr/bin/env bash
# kksimp/ail#2896, the Mac job: the compiler's peak memory building Ail-LLM, before and after (second round).
# Use a new WORK_DIR, not the first round's.
#   bash jobs/2896/mac.sh WORK_DIR LLM_REPO [SHA]
# LLM_REPO is a local clone of Ail-LLM (only read). Run it alone on the machine. It writes only under WORK_DIR and the
# ail checkout's worktree list. The last line is the verdict.
set -u
work=${1:?usage: mac.sh WORK_DIR LLM_REPO [SHA]}; llm=${2:?usage: mac.sh WORK_DIR LLM_REPO [SHA]}
new=${3:-ffcc3b36}; base=c75b06d9; llm_rev=6809751
repo=$(git rev-parse --show-toplevel); here=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$work"; work=$(cd "$work" && pwd); llm=$(cd "$llm" && pwd)
export AIL_CACHE_DIR="$work/cache" AIL_FIX=0 AIL_CHECK_TESTS=0 AIL_HUGE_PAGES=1
fails=0; red() { fails=$((fails + 1)); echo "RED $*"; }
git -C "$repo" fetch -q origin main claude/project-thread-9qp29r-emit
for n in base new; do
    [ -d "$work/$n" ] || git -C "$repo" worktree add -q --detach "$work/$n" "${!n}" || exit 2
    (cd "$work/$n" && ./ail help >/dev/null 2>"$work/$n.err") || { tail -5 "$work/$n.err"; echo "RED $n compiler"; exit 1; }
done
# RUN NAME CMD...: wall time and peak physical footprint, with the free memory at the start.
run() {
    local name=$1 rc; shift
    local free; free=$(vm_stat | awk '/Pages free|purgeable:|File-backed/ {gsub(/\./, "", $NF); s += $NF} END {printf "%.2f", s * 16384 / 1073741824}')
    /usr/bin/time -l "$@" >"$work/$name.out" 2>"$work/$name.err"; rc=$?
    awk -v n="$name" -v f="$free" -v rc=$rc '/ real / {w = $1} /peak memory footprint/ {p = $1} END {printf "%-22s %7.1f s  peak %5.2f GB  free at start %s GB  exit %d\n", n, w, p / 1073741824, f, rc}' "$work/$name.err"
    [ $rc = 0 ] || red "$name"
}
echo "== Ail-LLM"
if [ ! -d "$work/llm" ]; then
    git clone -q "$llm" "$work/llm" && git -C "$work/llm" checkout -q $llm_rev || { echo "RED Ail-LLM checkout"; exit 1; }
    ln -s "$work/base" "$work/llm/.ail-src"
    g="$work/base/compiler/guide"; o="$work/llm/build/guide-lite"; mkdir -p "$o"
    cp "$g/chart.ail" "$g/grammar.ail" "$g/grammar_text.ail" "$o/"
    sed -e '/^use load$/d' -e 's/^use syntax$/use ailc.syntax/' -e '/## The prelude and standard types the checks load/d' \
        -e '/cache load.LoadCache/d' -e '/cache: load.new_cache(),/d' "$g/guide.ail" > "$o/guide.ail"
    printf 'package ailguide\ndep ailc path ../../.ail-src/compiler caps fs,env,proc,clock,random\n' > "$o/ail.pkg"
fi
# Both compilers read base's runtime and std, so the programs they write must be the same bytes.
cd "$work/llm" || exit 2
for r in 1 2; do for n in base new; do
    AIL_ROOT="$work/base" AIL_COMPILER="$work/base/compiler" run "llm-$n-$r" "$work/$n/.native/ail" build --no-cache --gc default src/main.ail -o "$work/ail-llm-$n"
done; done
cmp "$work/ail-llm-base" "$work/ail-llm-new" && echo "same bytes" || red "Ail-LLM differs"
echo "logs in $work; remove its worktrees base and new with git worktree remove --force"
[ $fails = 0 ] && echo "JOB 2896-MAC GREEN" || { echo "JOB 2896-MAC RED ($fails)"; exit 1; }
