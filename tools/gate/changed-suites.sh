#!/usr/bin/env bash
# The suites the Mac gate must run for a diff (partial gate). Conservative: anything not listed here is a FULL gate.
#   tools/gate/changed-suites.sh [BASE]   prints `FULL` or the suite names (shards as in suites.txt), one line
# The cloud Linux gate runs everything on every chain; the Mac only has to add what is Mac-specific or reads the changed paths.
# Classes, from the changed paths (git diff BASE...HEAD, default origin/main):
#   docs     docs/**, *.md, llms*.txt, CHANGELOG                  -> docs api_card spec
#   data     corpus/**, examples/**, tests/cases/**, tests/corpus  -> examples corpus corpus_sets cases mistakes
#   std      std/** (plus docs/data)                               -> the above plus std native_matrix native_misc nativex agent_tools apicontract
#   anything else (compiler/, rt, a64, tools/, ail, SEED_TAG, tests/native, unknown) -> FULL
# The full gate stays the release rule (ADR 0925) and the Mac gate before every seed and the 0.3 tag; run it nightly otherwise.
base=${1:-origin/main}
files=$(git diff --name-only "$base"...HEAD 2>/dev/null) || { echo FULL; exit 0; }
[ -n "$files" ] || { echo "docs"; exit 0; }
cls=0 # 1 docs, 2 data, 3 std
while IFS= read -r f; do
  case "$f" in
    docs/* | *.md | llms*.txt) c=1 ;;
    corpus/* | examples/* | tests/cases/* | tests/corpus/*) c=2 ;;
    std/*) c=3 ;;
    *) echo FULL; exit 0 ;;
  esac
  [ "$c" -gt "$cls" ] && cls=$c
done <<EOF2
$files
EOF2
# Suite names are the exact lines of suites.txt, so shards (cases@0/4) are kept whole.
pick() { grep -v '^#' tools/gate/suites.txt | grep -E "^($1)(@|$)" | tr '\n' ' '; }
case $cls in
  1) pick 'docs|api_card|spec' ;;
  2) pick 'docs|api_card|spec|examples|corpus|corpus_sets|cases|mistakes' ;;
  3) pick 'docs|api_card|spec|examples|corpus|corpus_sets|cases|mistakes|std|native_matrix|native_misc|nativex|agent_tools|apicontract' ;;
esac
echo
