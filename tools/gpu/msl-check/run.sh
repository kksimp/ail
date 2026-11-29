#!/usr/bin/env bash
# Checks the MSL kernels of std/gpu/quant.ail on any host with a C++ compiler: extracts each kernel's source, runs it
# thread by thread against a C++ stand-in for the Metal types (inc/metal_stdlib), and compares every sum with the
# definition of type.bytes.25 written out in check.cpp. It checks arithmetic and indexing, not Metal compilation.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
python3 - "$here/../../../std/gpu/quant.ail" "$tmp" <<'PY'
import re, sys
src, out = sys.argv[1], sys.argv[2]
for line in open(src):
    m = re.match(r'^(Q[0-9A-Z_]+)_MSL := "(.*)"$', line.rstrip('\n'))
    if m:
        t = m.group(2)
        t = re.sub(r'\\(.)', lambda g: '\n' if g.group(1) == 'n' else g.group(1), t)
        open(f"{out}/{m.group(1).lower()}.metal", "w").write(t)
PY
ls "$tmp" | grep -q metal || { echo "no kernels found in quant.ail"; exit 1; }
# The `_rows` kernels take RPT (rows a thread) as a `#define` put before them; check several.
for rpt in 1 2 3 4; do
    "${CXX:-g++}" -std=c++17 -O1 -Wno-attributes -DRPT=$rpt -I"$here/inc" -I"$tmp" -o "$tmp/check" "$here/check.cpp"
    "$tmp/check"
done
