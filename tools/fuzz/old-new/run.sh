#!/usr/bin/env bash
# What a release may not do: make a program end worse than it did in the last one (ADR 1959).
#
#   tools/fuzz/old-new/run.sh v0.3.1            # everything against that release, about two hours on four cores
#   SAMPLE=10 tools/fuzz/old-new/run.sh v0.3.1  # every tenth program, for one look at a change
#
# 1. Random programs against models in Python, with the new compiler alone: flow, closures, patterns, bounds, strings.
# 2. tests/native/run and the three tables of tables.py (handled errors, references in collections, conversions),
#    the old compiler against the new one. What ends differently on purpose goes into expected.txt with its rule.
# Builds the old release's compiler from its tag in a worktree of its own; the working tree is the new one.
# JOBS (default: half the processors) programs run at a time. Exit 1 when a program is wrong or ends differently.
set -euo pipefail
tag="${1:?usage: tools/fuzz/old-new/run.sh TAG}"
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../../.." && pwd)"
sample="${SAMPLE:-1}"
cores="$(getconf _NPROCESSORS_ONLN)"
jobs="${JOBS:-$(((cores + 1) / 2))}"
work="$root/.native/old-new"
old="$work/$tag"
mkdir -p "$work"
if [ ! -d "$old" ]; then
    git -C "$root" rev-parse -q --verify "refs/tags/$tag" >/dev/null || git -C "$root" fetch -q origin tag "$tag" --no-tags
    git -C "$root" worktree add --detach "$old" "$tag" >/dev/null
fi
(cd "$old" && ./ail run examples/hello.ail)
(cd "$root" && ./ail run examples/hello.ail)
bad=0
for model in flow closures patterns bounds strings; do
    echo "== $model"
    python3 -I "$here/$model.py" "$root" 1 $((100 / sample + 1)) || bad=1
done
echo "== flow, with errors"
ERR=1 python3 -I "$here/flow.py" "$root" 1 $((50 / sample + 1)) || bad=1
echo "== $tag against this tree"
python3 -I "$here/tables.py" "$work/tables"
find "$root/tests/native/run" "$work/tables" -maxdepth 1 -name '*.ail' | LC_ALL=C sort | awk -v n="$sample" 'NR % n == 0' >"$work/programs"
python3 -I "$here/compare.py" "$old" "$root" "$work/programs" "$jobs" || bad=1
if [ "$bad" = 0 ]; then echo "OLD-NEW GREEN"; else echo "OLD-NEW RED"; fi
exit "$bad"
