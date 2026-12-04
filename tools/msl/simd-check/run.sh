#!/usr/bin/env bash
# Checks the MSL emitter's SIMD-group row kernels (kksimp/ail#1651, std.gpu.6) on any host with g++ 11 or later: takes
# the kernels of the golden tests/msl/simd.msl (tools/msl/run.sh checks the emitter prints it), runs them with
# a C++ stand-in for a SIMD group (shim.h) and compares every row with the defined order. Not a Metal compile.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
#   run.sh        the golden tests/msl/simd.msl
#   run.sh uN     the emitter's output with AIL_GPU_SIMD=uN (runs of N steps a lane)
src="$here/../../../tests/msl/simd.msl"
def=""
if [ -n "${1:-}" ]; then
    (cd "$here/../../.." && AIL_GPU_SIMD="$1" ./ail run compiler gpu-msl tests/msl/simd.ail 2>/dev/null) > "$tmp/simd.msl"
    src="$tmp/simd.msl"; def="-DUNROLL=${1#u}"
fi
python3 - "$src" "$tmp/kernels.h" <<'PY'
import re, sys
out, name, body = [], None, []
def flush():
    if name and body:
        base = re.sub(r"\d+$", "", name)  # main_irow0 -> main_irow, so adding a kernel keeps the names
        text = "\n".join(body).replace("kernel void %s(" % name, "kernel void %s(" % base)
        out.append("namespace k_%s {\n%s\n}" % (base, text))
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
