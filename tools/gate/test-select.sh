#!/usr/bin/env bash
# Tests what the gate chooses to run (ADR 1658): changed-suites.sh, the lists of mac-gate.sh and the limits of gate-width.sh.
#   tools/gate/test-select.sh      from anywhere in the repository; builds nothing, about a second. The `docs` suite runs it.
# Prints one RED line per failure; the last line is `SELECT GREEN` or `SELECT RED (N)`.
set -u
cd "$(git rev-parse --show-toplevel)"
unset GATE_MB_PER_JOB GATE_RESERVE_MB GATE_JOBS_MAX GATE_LOAD_MAX GATE_TOTAL_CAP_MB GATE_SWAP_GROW_MB GATE_HOLD_S
fails=0
red() { fails=$((fails+1)); echo "RED $1"; }
is() { [ "$2" = "$3" ] || red "$1: got \`$2\`, want \`$3\`"; }
pick() { printf '%s\n' "$@" | tools/gate/changed-suites.sh -; }
has() { case " $(pick "$1") " in *" $2 "*) ;; *) red "a change to $1 must run $2" ;; esac; }
all=$(grep -v '^#' tools/gate/suites.txt); final=$(grep -v '^#' tools/gate/mac-final.txt)

# A change to what picks, runs or judges the suites could hide any failure: everything runs.
for f in mac-gate.sh gate.ail suites.txt mac-final.txt changed-suites.sh shardcover.awk hostfree.txt a-new-file; do
  is "tools/gate/$f" "$(pick std/list.ail "tools/gate/$f")" FULL
done
for f in SEED_TAG ail compiler/main.ail tools/self-host/run.sh unlisted/path; do is "$f" "$(pick "$f")" FULL; done
# A gate file that one suite reads runs that suite, and one that no suite reads adds nothing.
has tools/gate/nativex.ail nativex@3/4; has tools/gate/nativex.ail selfhost1
has tools/gate/spec.ail spec@0/4; has tools/gate/pe.ail pe; has tools/gate/net_server.py net
is "a script no suite reads" "$(pick tools/gate/batch.sh tools/gate/win-gate.ps1)" "$(pick docs/status.md)"
is "a test only the docs suite runs" "$(pick tools/gate/test-stale-cli.sh)" "$(pick docs/status.md)"
# The packages that build the whole checker are a suite of their own, which goes wherever `cases` goes.
has compiler/mir/lower.ail guide; has compiler/guide/guide.ail guide; has tests/cases/packages/guide_names/main.ail guide
has compiler/mir/lower.ail checkfuzz; has compiler/rt/native/core.ail checkfuzz
for f in compiler/mir/lower.ail compiler/rt/native/core.ail compiler/check/check.ail tools/fuzz/model/run.py; do has "$f" modelfuzz; done
for f in compiler/check/check.ail compiler/load/resolve.ail tools/fuzz/module/run.py; do has "$f" samecheck@1/3; done
# Every gate file has a line of its own or is FULL, never the `tools/*` line (misc and docs).
for f in $(git ls-files tools/gate); do case " $(pick "$f") " in *" misc "*) red "$f falls through to the tools/* line" ;; esac; done

mac() { GATE_FAKE_OS=Darwin tools/gate/mac-gate.sh --list "$@" 2>/dev/null; }
linux() { GATE_FAKE_OS=Linux tools/gate/mac-gate.sh --list "$@" 2>/dev/null; }
is "Mac, no arguments" "$(mac)" "$final"
is "Mac --full" "$(mac --full)" "$all"
is "Linux, no arguments" "$(linux)" "$all"
is "Linux --final" "$(linux --final)" "$final"
is "Mac, a suite by name" "$(mac spec@0/4)" "spec@0/4"
is "Mac --changed, base unknown" "$(mac --changed no-such-ref)" "$final"
is "Linux --changed, base unknown" "$(linux --changed no-such-ref)" "$all"
is "Mac --changed, no diff" "$(mac --changed HEAD)" ""
mac --no-such-option >/dev/null && red "an unknown option must fail"

limits() { GATE_FAKE_OS=$1 bash -c '. tools/gate/gate-width.sh; echo "$GATE_MB_PER_JOB $GATE_RESERVE_MB $GATE_JOBS_MAX $GATE_TOTAL_CAP_MB $GATE_LOAD_MAX"'; }
is "Mac limits" "$(limits Darwin)" "512 1024 8 0 12"
is "Linux limits" "$(limits Linux)" "1024 3072 6 0 6"
is "a value in the environment wins" "$(GATE_JOBS_MAX=2 limits Darwin)" "512 1024 2 0 12"
width() { GATE_FAKE_OS=Darwin GATE_FAKE_FREE_MB=$1 bash -c '. tools/gate/gate-width.sh; gate_width 8'; }
is "width, 3 GB free" "$(width 3072)" 4; is "width, no memory" "$(width 500)" 1; is "width, 8 GB free" "$(width 8192)" 8
hold() { # hold LOAD SWAP1 SWAP2: the second tick's answer
  GATE_FAKE_OS=Darwin GATE_FAKE_LOAD=$1 bash -c '. tools/gate/gate-width.sh; GATE_FAKE_SWAP_MB=$0; gate_hold; GATE_FAKE_SWAP_MB=$1; gate_hold && echo hold || echo go' "$2" "$3"
}
is "load 11" "$(hold 11 100 100)" go; is "load 12" "$(hold 12 100 100)" hold; is "swap grows 64 MB" "$(hold 1 100 164)" hold

[ $fails = 0 ] && echo "SELECT GREEN" || echo "SELECT RED ($fails)"
[ $fails = 0 ]
