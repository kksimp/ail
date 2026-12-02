#!/usr/bin/env bash
# Mac job for the decode session (std.neural.21 to 26, ADR 1467): runs the case that feeds, truncates, resets and submits
# a small model on Core ML and checks every pick, then the neural case. Prints the case's output against its expected
# output; silence in the diff is green. Free, pushes nothing, about a minute.
# Usage: bash tools/neural/mac-session-job.sh [BRANCH=claude/neural-decode-session] [REPO=~/ail]
# Last line: DONE.
BR=${1:-claude/neural-decode-session}; REPO=${2:-$HOME/ail}
W=$(mktemp -d); export TMPDIR=$W
cd "$REPO" || exit 2; git fetch -q origin 2>/dev/null
git worktree add -q --detach "$W/t" "origin/$BR" || exit 2
trap 'cd "$REPO"; git worktree remove --force "$W/t"; rm -rf "$W"' EXIT
cd "$W/t" || exit 2
echo "# neural session mac job: $(git rev-parse HEAD), $(uname -sm) $(sw_vers -productVersion 2>/dev/null) $(date -u +%FT%TZ), load $(sysctl -n vm.loadavg)"
for c in std_neural_session std_neural; do
  echo "=== $c"
  ./ail run "tests/cases/$c.ail" >"$W/$c.out" 2>"$W/$c.err"; echo "exit $?"
  head -n 5 "$W/$c.err"
  diff "$W/$c.out" "tests/cases/$c.out" && echo "same as tests/cases/$c.out"
done
echo DONE
