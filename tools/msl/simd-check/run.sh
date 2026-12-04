#!/usr/bin/env bash
# Checks the MSL emitter's SIMD-group row kernels (kksimp/ail#1651, std.gpu.6) on any host with g++ 11 or later: takes
# the kernels of the golden tests/msl/simd.msl (tools/msl/run.sh checks the emitter prints it), runs them with
# a C++ stand-in for a SIMD group (shim.h) and compares every row with the defined order. Not a Metal compile.
#   run.sh             the golden (lane-stride order)
#   run.sh chunk       the emitter's output with AIL_GPU_SIMD=chunk (contiguous blocks a lane)
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
src="$here/../../../tests/msl/simd.msl"
def=""
if [ "${1:-}" = chunk ]; then
    (cd "$here/../../.." && AIL_GPU_SIMD=chunk ./ail run compiler gpu-msl tests/msl/simd.ail 2>/dev/null) > "$tmp/simd.msl"
    src="$tmp/simd.msl"; def="-DCHUNK"
fi
python3 - "$src" "$tmp/kernels.h" <<'PY'
import re, sys
out, name, body = [], None, []
def flush():
    if name and body:
        out.append("namespace k_%s {\n%s\n}" % (name, "\n".join(body)))
for line in open(sys.argv[1]):
    line = line.rstrip("\n")
    m = re.match(r"^(\w+): offloaded$", line)
    if m:
        flush(); name, body = m.group(1), []; continue
    if line.startswith(("#pragma", "#include", "using namespace", "//")) or re.match(r"^\w+: not offloaded", line):
        continue
    body.append(line)
flush()
open(sys.argv[2], "w").write("\n".join(out) + "\n")
PY
"${CXX:-g++}" -std=c++20 -O1 -fwrapv -ffp-contract=off $def -Wno-attributes -pthread -I"$here" -I"$tmp" -o "$tmp/check" "$here/check.cpp"
"$tmp/check"
