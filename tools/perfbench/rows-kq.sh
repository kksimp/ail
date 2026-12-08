#!/usr/bin/env bash
# One-token K-quant rows at decode shapes, old kernels against new: builds tools/perfbench/micro/rows_kq_decode.ail with
# this tree's compiler (new) and with BASE's (old, default origin/main, a worktree under .native/), then runs the two
# binaries one after the other, twice. Threads default to 1 and 4.
#   tools/perfbench/rows-kq.sh [BASE] [threads...]
set -euo pipefail
root=$(git rev-parse --show-toplevel)
cd "$root"
base=${1:-origin/main}
[ $# -gt 0 ] && shift
threads=("$@")
[ ${#threads[@]} -eq 0 ] && threads=(1 4)
out=.native/rows-kq
mkdir -p "$out"
git fetch -q origin 2>/dev/null || true
want=$(git rev-parse "$base^{commit}")
if [ ! -e "$out/base/.git" ] || [ "$(git -C "$out/base" rev-parse HEAD)" != "$want" ]; then
    git worktree remove --force "$out/base" 2>/dev/null || rm -rf "$out/base"
    git worktree prune
    git worktree add -q --detach "$out/base" "$want"
fi
echo "building new ($(git rev-parse --short HEAD))"
./ail build tools/perfbench/micro/rows_kq_decode.ail -o "$out/new"
echo "building old ($(git rev-parse --short "$want"))"
(cd "$out/base" && ./ail build "$root/tools/perfbench/micro/rows_kq_decode.ail" -o "$root/$out/old")
for round in 1 2; do
    for which in old new; do
        echo "== $which (round $round)"
        "$out/$which" "${threads[@]}"
    done
done
