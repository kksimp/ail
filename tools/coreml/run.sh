#!/usr/bin/env bash
# Core ML probe for #1956 (macOS only): the speed of one fp16 product, 1536 -> 8960 and 1536 -> 151,936, on the CPU, the GPU
# and the Neural Engine through Core ML, the compile and load times, and the peak memory; then the AIL reachability probe.
# Self-setting-up: a venv in $WORK for coremltools, swiftc for the timer. Run from the repository root: tools/coreml/run.sh
set -u
cd "$(git rev-parse --show-toplevel)" || exit 2
[ "$(uname -s)" = Darwin ] || { echo "macOS only"; exit 2; }
here=tools/coreml
WORK="${AIL_COREML_WORK:-${TMPDIR:-/tmp}/ail-coreml-probe}"
mkdir -p "$WORK"
secs="${1:-5}"
if [ ! -x "$WORK/venv/bin/python" ]; then python3 -m venv "$WORK/venv" && "$WORK/venv/bin/pip" install -q coremltools numpy || exit 2; fi
if [ ! -d "$WORK/up.mlpackage" ]; then "$WORK/venv/bin/python" "$here/make_models.py" "$WORK" || exit 2; fi
swiftc -O "$here/bench.swift" -o "$WORK/bench" || exit 2
for m in up head; do
  t0=$(date +%s)
  [ -d "$WORK/$m.mlmodelc" ] || xcrun coremlcompiler compile "$WORK/$m.mlpackage" "$WORK" >/dev/null || exit 2
  echo "compile $m: $(( $(date +%s) - t0 )) s (0 when cached)"
  for u in cpu gpu ne; do
    /usr/bin/time -l "$WORK/bench" "$WORK/$m.mlmodelc" $u "$secs" 2>"$WORK/time.txt" || { echo "FAILED $m $u"; tail -3 "$WORK/time.txt"; continue; }
    echo "  peak RSS: $(awk '/maximum resident/ {printf "%.0f MB", $1/1048576}' "$WORK/time.txt")"
  done
done
echo "--- AIL reachability probe"
./ail run "$here/probe.ail" -- "$WORK/up.mlmodelc" 2>&1 | head -20
echo "--- same shapes on Metal and the CPU: the product kernels' numbers are in tools/gpu/mm (run its run.sh) and tools/perfbench"
