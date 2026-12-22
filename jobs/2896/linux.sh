#!/usr/bin/env bash
# kksimp/ail#2896, job 1 (ail-linux or Evas-PC WSL2, x86-64 Linux). Where the compiler's memory goes, and what the
# candidate fixes do. From an ail checkout with this branch fetched:
#   bash jobs/2896/linux.sh WORK_DIR
# Run it alone on the machine (about 12 builds of the compiler). It writes only under WORK_DIR and the checkout's
# worktree list; the last lines are the summary. Exit 0 when every branch checked, built and gave the same bytes.
set -u
work=${1:?usage: linux.sh WORK_DIR}
repo=$(git rev-parse --show-toplevel)
here=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$work"; work=$(cd "$work" && pwd)
export AIL_CACHE_DIR="$work/cache" AIL_FIX=0 AIL_CHECK_TESTS=0
base=e2f012db
names="stats sources copies heapgoal"
declare -A sha=([stats]=53c19ade8471ff278eedfdfbd30b35b56f37735c [sources]=2227d13db6040b79ea1547dc300c8679e0c59844 [copies]=a43fdb16a1f9fe6c4ab2d3fa4dc5be6ead3b1b10 [heapgoal]=4a61d9ce422407f4387e9f4f05126de70d20040f)
fails=0
red() { fails=$((fails + 1)); echo "RED $*"; }
git -C "$repo" fetch -q origin claude/project-thread-9qp29r-{stats,sources,copies,heapgoal} main
tree() { [ -d "$work/$1" ] || git -C "$repo" worktree add -q --detach "$work/$1" "$2" || exit 2; }
tree base $base
free -m | sed -n 1,3p
cd "$work/base" || exit 2
./ail help >/dev/null 2>"$work/base.err" || { tail -5 "$work/base.err"; echo "RED base compiler"; exit 1; }
cp .native/ail "$work/ail-base"
build() { # COMPILER SRC_DIR TARGET OUT: SRC_DIR's compiler, built from inside SRC_DIR as seed.sh does
    (cd "$2" && python3 "$here/peak.py" "$4.hex" "$4.err" "$1" build compiler/main.ail compiler/rt/native "$3" 0 0 std)
}
built=""
for n in $names; do
    tree $n ${sha[$n]}
    echo "== $n ${sha[$n]}"
    ./ail check "$work/$n/compiler" >"$work/$n.check" 2>&1 || { red "$n check"; grep -m 12 'error' "$work/$n.check"; continue; }
    changed=$(cd "$work/$n" && git diff --name-only $base HEAD | grep '\.ail$' | sed "s|^|$work/$n/|")
    ./ail fmt --check $changed >"$work/$n.fmt" 2>&1 || { red "$n fmt"; head -40 "$work/$n.fmt"; }
    build "$work/ail-base" "$work/$n" x86_64-linux "$work/ail-$n" || { red "$n build"; grep -m 12 error "$work/ail-$n.err"; continue; }
    perl -ne 'chomp; print pack("H*", $_)' "$work/ail-$n.hex" > "$work/ail-$n" && chmod +x "$work/ail-$n"
    built="$built $n"
done
# The macOS and Windows forms of the heap goal must at least lower and link.
case "$built" in *heapgoal*)
    for t in aarch64-macos x86_64-windows; do
        build "$work/ail-base" "$work/heapgoal" $t "$work/heapgoal-$t" || red "heapgoal $t"
    done ;;
esac
# Every compiler builds the same tree (base): same bytes wanted, peak and time compared, two rounds in turn.
for round in 1 2; do
    for n in base $built; do
        echo "-- round $round: $n builds base"
        build "$work/ail-$n" "$work/base" x86_64-linux "$work/out-$n" || red "$n run"
        sha256sum < "$work/out-$n.hex" | cut -c1-16
        cmp -s "$work/out-base.hex" "$work/out-$n.hex" || red "$n output differs from base"
    done
done
# Live data per phase, with the collector's census by object kind in the .err files.
for n in $built; do
    [ $n = heapgoal ] && continue
    echo "-- phases: $n builds base"
    AIL_BUILD_STATS=1 AIL_GC_STATS=1 build "$work/ail-$n" "$work/base" x86_64-linux "$work/phase-$n" || red "$n phases"
    grep -B1 '^build:' "$work/phase-$n.err" | grep '^gc census' | sed 's/^/     /'
done
echo "logs in $work (worktrees base $names: remove with git worktree remove --force)"
[ $fails = 0 ] && echo "JOB 2896-1 GREEN" || echo "JOB 2896-1 RED ($fails)"
[ $fails = 0 ]
