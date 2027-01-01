#!/usr/bin/env bash
# The suites a partial (lazy) gate must run for a diff: daytime chain gates run only these, the full gate runs nightly and
# before every seed and tag (ADR 0925).
#   tools/gate/changed-suites.sh [BASE]   prints `FULL` or the suite names (shards as in suites.txt, plus selfhost1), one line
#   tools/gate/changed-suites.sh -        the same for a list of paths on stdin (tools/gate/test-select.sh)
# Every changed path adds the suites that read it (git diff BASE...HEAD, default origin/main); docs and fmt always run.
# FULL only for what every suite depends on: the parts of the gate that pick the suites, run them or read their verdicts
# (a mistake there could hide a failure of any suite), the seed and entry points, and paths not listed below. A gate file
# that one suite reads adds that suite, and a script no verdict of this gate comes from adds none (ADR 1658). A new file in
# tools/gate is FULL until it has a line here. On the Mac, mac-gate.sh reads FULL as the final list (mac-final.txt).
# --no-renames: a moved file counts at its old path too.
base=${1:-origin/main}
if [ "$base" = - ]; then files=$(cat)
else files=$(git diff --name-only --no-renames "$base"...HEAD 2>/dev/null) || { echo FULL; exit 0; }; fi
want="docs|api_card|fmt"
extra=""
add() { want="$want|$1"; }
while IFS= read -r f; do
  case "$f" in
    "") ;;
    tools/gate/nativex.ail) add 'nativex'; extra=selfhost1 ;;
    tools/gate/goldens.ail) add 'nativex|native_misc|golden'; extra=selfhost1 ;;
    tools/gate/spec.ail) add 'spec' ;;
    tools/gate/parity.ail) add 'parity' ;;
    tools/gate/globals.ail) add 'globals' ;;
    tools/gate/counts.ail | tests/counts/*) add 'counts' ;;
    tools/gate/asm.ail) add 'asm' ;;
    tools/gate/pe.ail) add 'pe' ;;
    tools/gate/test-stale-cli.sh) ;; # the docs suite alone runs it, and docs always runs
    tools/gate/net_server.py | tools/gate/attach_server.py) add 'net|agent_tools' ;;
    # Merging, cards, the fan-out and the Windows gate: no suite of this gate reads them. gate-width.sh sets how many run at once.
    tools/gate/batch.sh | tools/gate/batch-checks.sh | tools/gate/merge-prs.sh | tools/gate/union-docs.py | tools/gate/regen-cards.sh | \
      tools/gate/ready-check.sh | tools/gate/test-select.sh | tools/gate/gate-width.sh | tools/gate/weights.txt | tools/gate/fanout.sh | \
      tools/gate/win-gate.ps1 | tools/gate/win-shipped-tools.ps1 | tools/gate/ps1-args-test.ps1 | tools/gate/test-two-shells.ps1) ;;
    tools/gate/* | SEED_TAG | ail | ail.ps1 | tools/release/* | tools/self-host/* | compiler/main.ail) echo FULL; exit 0 ;;
    docs/spec/*) add 'spec' ;;
    docs/* | *.md | llms*.txt | LICENSE | NOTICE) ;;
    corpus/* | tests/corpus/*) add 'corpus|corpus_sets' ;;
    examples/*) add 'examples|counts' ;;
    tests/cases/*) add 'cases' ;;
    tests/native/*) add 'nativex|native_misc'; extra=selfhost1 ;;
    tests/golden/*) add 'golden' ;;
    tests/*) add 'cases|misc' ;;
    std/gpu/*) add 'std|cases|spec|counts' ;;
    std/net/* | std/tls/* | std/crypto/*) add 'std|cases|spec|net|crypto|cert|counts' ;;
    std/*) add 'std|cases|spec|native_matrix|agent_tools|apicontract|counts' ;;
    compiler/rt/* | compiler/mir/* | compiler/x64/* | compiler/a64/* | compiler/codegen/*)
      add 'nativex|native_misc|native_matrix|cases|spec|std|examples|golden|stress|asm|limits|globals|ffi_abi|pe|sched|net|crypto|checkfuzz|counts|modelfuzz'
      extra=selfhost1 ;;
    compiler/check/* | compiler/parse/* | compiler/load/* | compiler/syntax/*)
      add 'cases|spec|checkbench|check_tests|mistakes|golden|examples|explain|fix|checkfuzz|modelfuzz|samecheck|contracts'; extra=selfhost1 ;;
    compiler/fmt/*) add 'golden|cases'; extra=selfhost1 ;;
    compiler/explain/*) add 'explain|golden'; extra=selfhost1 ;;
    compiler/*) add 'cases|spec|golden|examples|cli|misc|agent_tools|api_queries|edit|diff|try|modelfuzz|samecheck'; extra=selfhost1 ;;
    tools/gpu/* | tools/perfbench/* | tools/bench/* | tools/tokbench/* | tools/native/*) add 'misc' ;;
    tools/native-tls/*) add 'crypto|net|cert' ;;
    tools/corpus/*) add 'corpus|corpus_sets' ;;
    tools/fuzz/*) add 'toolfuzz|checkfuzz|modelfuzz|samecheck' ;;
    tools/*) add 'misc|docs' ;;
    *) echo FULL; exit 0 ;;
  esac
done <<EOF2
$files
EOF2
# `guide` is the part of the package cases that builds the whole checker (ADR 1658): it runs whenever `cases` does.
case "|$want|" in *"|cases|"*) add guide ;; esac
# Suite names are the exact lines of suites.txt, so shards (cases@0/4) are kept whole.
sel=$(grep -v '^#' tools/gate/suites.txt | grep -E "^($want)(@|$)" | tr '\n' ' ')
echo "$sel$extra"
