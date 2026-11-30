#!/usr/bin/env bash
# Checks the device math of std.gpu.10-13 without a GPU: sf64.h against hardware doubles, every kernel of ops.h
# run as C++ against the CPU's expressions, and the generated MSL in std/gpu/decode.ail up to date. From the repo root.
set -euo pipefail
cd "$(dirname "$0")/../.."
out=$(mktemp -d)
g++ -O1 -ffp-contract=off -std=c++17 -o "$out/sf64" tools/gpu/test_sf64.cpp
g++ -O1 -ffp-contract=off -std=c++17 -pthread -o "$out/ops" tools/gpu/test_ops.cpp
g++ -O1 -ffp-contract=off -std=c++17 -pthread -o "$out/ops32" tools/gpu/test_ops32.cpp
for r in 1 2 4; do g++ -O1 -ffp-contract=off -std=c++17 -pthread -DFQ_R=$r -o "$out/fused32_$r" tools/gpu/test_fused32.cpp; done
"$out/sf64"
"$out/ops"
"$out/ops32"
for r in 1 2 4; do "$out/fused32_$r"; done
python3 tools/gpu/gen_msl.py --check
python3 tools/gpu/gen_quant_msl.py --check
rm -rf "$out"
