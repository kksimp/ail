#!/usr/bin/env bash
# Checks the device math of std.gpu.10-13 without a GPU: sf64.h against hardware doubles, every kernel of ops.h
# run as C++ against the CPU's expressions, and the generated MSL in std/gpu/decode.ail up to date. From the repo root.
set -euo pipefail
cd "$(dirname "$0")/../.."
out=$(mktemp -d)
g++ -O1 -ffp-contract=off -std=c++17 -o "$out/sf64" tools/gpu/test_sf64.cpp
g++ -O1 -ffp-contract=off -std=c++17 -pthread -o "$out/ops" tools/gpu/test_ops.cpp
g++ -O1 -ffp-contract=off -std=c++17 -pthread -o "$out/ops32" tools/gpu/test_ops32.cpp
g++ -O1 -ffp-contract=off -std=c++17 -pthread -o "$out/product32" tools/gpu/test_product32.cpp
g++ -O1 -ffp-contract=off -std=c++17 -pthread -o "$out/prod32s" tools/gpu/test_prod32s.cpp
for cfg in "1 32" "2 32" "4 32" "1 1" "1 4" "2 8" "4 4"; do set -- $cfg; g++ -O1 -ffp-contract=off -std=c++17 -pthread -DFQ_R=$1 -DFQ_NO=$2 -o "$out/fused32_$1_$2" tools/gpu/test_fused32.cpp; done
"$out/sf64"
"$out/ops"
"$out/ops32"
"$out/product32" | tail -1
"$out/prod32s" | tail -1
g++ -O1 -ffp-contract=off -std=c++17 -o "$out/gemvk" tools/gpu/test_gemvk.cpp
"$out/gemvk" | tail -1
if grep -nE '^}\s+\\$' tools/gpu/msl/layer32.h tools/gpu/msl/prod32s.h tools/gpu/msl/gemvk.h; then exit 1; fi  # a macro's last line must not continue (it would swallow the next line in Metal only)
for cfg in "1 32" "2 32" "4 32" "1 1" "1 4" "2 8" "4 4"; do set -- $cfg; "$out/fused32_$1_$2"; done
python3 tools/gpu/gen_msl.py --check
python3 tools/gpu/gen_quant_msl.py --check
python3 tools/gpu/prod/gen.py --check
python3 tools/gpu/gen_kquant_msl.py --check
rm -rf "$out"
