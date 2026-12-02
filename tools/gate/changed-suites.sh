#!/usr/bin/env bash
# The suites a partial (lazy) gate must run for a diff: daytime chain gates run only these, the full gate runs nightly and
# before every seed and tag (ADR 0925).
#   tools/gate/changed-suites.sh [BASE]   prints `FULL` or the suite names (shards as in suites.txt, plus selfhost1), one line
# Every changed path adds the suites that read it (git diff BASE...HEAD, default origin/main); docs and fmt always run.
# FULL only for what every suite depends on: the gate itself, the seed and entry points, and paths not listed below.
base=${1:-origin/main}
files=$(git diff --name-only "$base"...HEAD 2>/dev/null) || { echo FULL; exit 0; }
want="docs|api_card|fmt"
extra=""
add() { want="$want|$1"; }
while IFS= read -r f; do
  case "$f" in
    "") ;;
    tools/gate/* | SEED_TAG | ail | ail.ps1 | tools/release/* | tools/self-host/* | compiler/main.ail) echo FULL; exit 0 ;;
    docs/spec/*) add 'spec' ;;
    docs/* | *.md | llms*.txt | LICENSE | NOTICE) ;;
    corpus/* | tests/corpus/*) add 'corpus|corpus_sets' ;;
    examples/*) add 'examples' ;;
    tests/cases/*) add 'cases' ;;
    tests/native/*) add 'nativex|native_misc'; extra=selfhost1 ;;
    tests/golden/*) add 'golden' ;;
    tests/*) add 'cases|misc' ;;
    std/gpu/*) add 'std|cases|spec' ;;
    std/net/* | std/tls/* | std/crypto/*) add 'std|cases|spec|net|crypto|cert' ;;
    std/*) add 'std|cases|spec|native_matrix|agent_tools|apicontract' ;;
    compiler/rt/* | compiler/mir/* | compiler/x64/* | compiler/a64/* | compiler/codegen/*)
      add 'nativex|native_misc|native_matrix|cases|spec|std|examples|golden|stress|asm|limits|globals|ffi_abi|pe|sched|net|crypto'
      extra=selfhost1 ;;
    compiler/check/* | compiler/parse/* | compiler/load/* | compiler/syntax/*)
      add 'cases|spec|checkbench|check_tests|mistakes|golden|examples|explain|fix|checkfuzz|contracts'; extra=selfhost1 ;;
    compiler/fmt/*) add 'golden|cases'; extra=selfhost1 ;;
    compiler/explain/*) add 'explain|golden'; extra=selfhost1 ;;
    compiler/*) add 'cases|spec|golden|examples|cli|misc|agent_tools|api_queries|edit|diff|try'; extra=selfhost1 ;;
    tools/gpu/* | tools/perfbench/* | tools/bench/* | tools/tokbench/* | tools/native/*) add 'misc' ;;
    tools/native-tls/*) add 'crypto|net|cert' ;;
    tools/corpus/*) add 'corpus|corpus_sets' ;;
    tools/fuzz/*) add 'toolfuzz|checkfuzz' ;;
    tools/*) add 'misc|docs' ;;
    *) echo FULL; exit 0 ;;
  esac
done <<EOF2
$files
EOF2
# Suite names are the exact lines of suites.txt, so shards (cases@0/4) are kept whole.
sel=$(grep -v '^#' tools/gate/suites.txt | grep -E "^($want)(@|$)" | tr '\n' ' ')
echo "$sel$extra"
