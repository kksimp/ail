#!/usr/bin/env bash
# Neural Engine research sweep for kksimp/ail#1956 (macOS only, measurement only): makes Core ML programs in several
# forms (tools/ne/research/make_variants.py), then for each one and each compute-unit setting prints where
# MLComputePlan puts its ops, the load time, the median time of a prediction, the peak memory, and how far the output
# is from the CPU-only output. From the repository root: tools/ne/research/run.sh [SECONDS] [NAME,NAME...]
# Self-setting-up: a venv for coremltools in $AIL_NE_WORK (default $TMPDIR/ail-ne-research), swiftc for the timer.
set -u
cd "$(git rev-parse --show-toplevel)" || exit 2
[ "$(uname -s)" = Darwin ] || { echo "macOS only"; exit 2; }
here=tools/ne/research
WORK="${AIL_NE_WORK:-${TMPDIR:-/tmp}/ail-ne-research}"
mkdir -p "$WORK"
secs="${1:-3}"
only="${2:-}"
echo "macOS $(sw_vers -productVersion) $(sysctl -n machdep.cpu.brand_string); load $(sysctl -n vm.loadavg)"
if [ ! -x "$WORK/venv/bin/python" ]; then python3 -m venv "$WORK/venv" && "$WORK/venv/bin/pip" install -q coremltools numpy || exit 2; fi
"$WORK/venv/bin/python" "$here/make_variants.py" "$WORK" $only 2>&1 | grep -v "Running MIL\|passes/s\|^$" | grep -i "macOS\|made\|have\|skip\|error\|Traceback" 
swiftc -O "$here/sweep.swift" -o "$WORK/sweep" 2>&1 | grep -v warning | head -20
[ -x "$WORK/sweep" ] || { echo "swiftc failed"; exit 2; }
for pkg in "$WORK"/*.mlpackage; do
  m=$(basename "$pkg" .mlpackage)
  if [ -n "$only" ] && ! echo ",$only," | grep -q ",$m,"; then continue; fi
  t0=$(date +%s)
  [ -d "$WORK/$m.mlmodelc" ] || xcrun coremlcompiler compile "$pkg" "$WORK" >/dev/null || { echo "COMPILE FAILED $m"; continue; }
  echo "== $m (compile $(( $(date +%s) - t0 )) s, weights $(du -sh "$pkg" | cut -f1)); load $(sysctl -n vm.loadavg)"
  for u in cpu gpu ne all; do
    ref=""; [ "$u" != cpu ] && ref="$WORK/$m.cpu.bin"
    /usr/bin/time -l "$WORK/sweep" "$WORK/$m.mlmodelc" $u "$secs" $ref 2>"$WORK/time.txt" | sed 's/^/  /' || { echo "  FAILED $m $u"; tail -3 "$WORK/time.txt"; continue; }
    echo "    peak RSS $(awk '/maximum resident/ {printf "%.0f MB", $1/1048576}' "$WORK/time.txt")"
  done
done
echo DONE
