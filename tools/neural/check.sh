#!/usr/bin/env bash
# Checks the Core ML packages std.neural writes, on any host (ADR 1451): tools/neural/bench.ail writes every bench case
# (writing only, where there is no Core ML) and tools/neural/validate.py loads each with coremltools and compares each
# op's inputs with what coremltools itself would write. Self-setting-up: a venv for coremltools in $AIL_NEURAL_WORK.
# From the repository root: tools/neural/check.sh [CASE,CASE...]
set -u
cd "$(git rev-parse --show-toplevel)" || exit 2
WORK="${AIL_NEURAL_WORK:-${TMPDIR:-/tmp}/ail-neural-check}"
mkdir -p "$WORK"
if [ ! -x "$WORK/venv/bin/python" ]; then python3 -m venv "$WORK/venv" && "$WORK/venv/bin/pip" install -q coremltools numpy || exit 2; fi
cases="${1:-up_f16,up_pal4g,up_pal4b32,up_q4c,up_q8b32,headarg_q4c,layer1_pal4g_s4,layer1_q4c}"
rm -rf "$WORK/pkgs"
if [ "$(uname -s)" = Darwin ]; then echo "on macOS the bench also compiles and times each case"; fi
./ail run tools/neural/bench.ail "$WORK/pkgs" 0.1 "$cases" | grep "^==" || exit 1
bad=0
for p in "$WORK"/pkgs/*.mlpackage; do
  out=$("$WORK/venv/bin/python" -I tools/neural/validate.py "$p" 2>&1 | grep -v "Failed to load\|passes/s\|Running MIL")
  rc=$?
  echo "$(basename "$p"): $(echo "$out" | grep -E "^loaded|^missing|Error" | tr '\n' ' ')"
  echo "$out" | grep -q "missing inputs: none" || bad=1
done
[ $bad = 0 ] && echo "all packages check" || { echo "SOME PACKAGES FAIL"; exit 1; }
