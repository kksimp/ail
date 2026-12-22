#!/usr/bin/env bash
# Checks msl/flashmx.h (std.gpu.55's MLX-shaped flash attention of prefill, `attn_flash_mx`) without a GPU: the kernel run as C++
# (test_flashmx.cpp) in Apple's fragment layout against a double-precision reference, for each head dimension, block, rows a
# SIMD group, SIMD groups a threadgroup and option the Prefiller and the benchmark use, under the address sanitizer. From the
# repo root. `test_flashmx.sh quick` runs the default configuration only; `asan` adds the address and undefined-behaviour
# sanitizers (an out-of-range read fails; about 10x slower).
set -euo pipefail
cd "$(dirname "$0")/../.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
# the Metal-only lines and address spaces out; the tiles as static arrays shared by the threadgroup's threads
sed -e '/^#include/d' -e '/^using namespace metal;/d' -e 's/<thread /</g' -e 's/^    threadgroup half \([a-z]*\)\[/    alignas(16) static half \1[/' \
    tools/gpu/msl/flashmx.h > "$out/flashmx.cpp.h"
grep -q 'static half ks\[' "$out/flashmx.cpp.h" && grep -q 'static half vs\[' "$out/flashmx.cpp.h"
# D BK TR NSG PF QH KF QT WIN (the first is the default)
cfgs=("128 32 1 4 1 0 0 0" "128 32 1 4 0 0 0 0 1")
flags=(-O2)
for a in "$@"; do [ "$a" = asan ] && flags=(-O1 -g -fsanitize=address,undefined); done
if [ "${1:-}" != quick ]; then
    cfgs+=("128 16 1 4 0 0 0 0" "128 32 1 4 1 0 1 0" "128 16 1 4 0 0 1 1" "128 32 1 4 1 0 0 1" "128 32 2 4 1 0 1 1"
        "128 16 2 2 1 1 0 0" "128 16 1 8 1 0 1 0" "128 16 1 8 0 0 1 1 1" "64 32 2 8 1 0 0 0 1" "64 64 1 4 1 0 0 0" "64 32 2 8 0 0 1 1" "32 16 1 2 1 0 0 0" "80 16 1 4 1 0 1 1")
fi
for cfg in "${cfgs[@]}"; do
    set -- $cfg
    g++ "${flags[@]}" -std=c++20 -Wno-attributes -DFM_D=$1 -DFM_BK=$2 -DFM_TR=$3 -DFM_NSG=$4 \
        -DFM_PF=$5 -DFM_QH=$6 -DFM_KF=$7 -DFM_QT=$8 -DFM_WIN=${9:-0} -I"$out" -o "$out/flashmx" tools/gpu/test_flashmx.cpp
    "$out/flashmx"
done
