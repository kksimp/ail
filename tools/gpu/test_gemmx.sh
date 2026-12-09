#!/usr/bin/env bash
# Checks msl/gemmx.h (std.gpu.55's MLX-shaped float batched product, `gemm_mx`) without a GPU: the kernel run as C++
# (test_gemmx.cpp) against a double-precision product, for each tile shape and option the Prefiller and the benchmark use,
# under the address sanitizer. From the repo root.
set -euo pipefail
cd "$(dirname "$0")/../.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
# the Metal-only lines and address spaces out; the tiles as static arrays shared by the threadgroup's threads
sed -e '/^#include/d' -e '/^using namespace metal;/d' -e 's/<thread /</g' -e 's/^    threadgroup \(MX_XT\|half\) \([a-z]*\)\[/    static \1 \2[/' \
    tools/gpu/msl/gemmx.h > "$out/gemmx.cpp.h"
grep -q 'static MX_XT xs\[' "$out/gemmx.cpp.h" && grep -q 'static half ws\[' "$out/gemmx.cpp.h"
# BM BN BK HMMA XF SGL DB PF XH ORDER
for cfg in "32 32 32 0 0 0 0 1 0 0" "32 32 32 0 0 0 0 0 0 0" "32 32 32 1 0 0 0 1 0 0" "32 32 32 1 0 1 0 1 0 0" \
    "32 32 32 0 1 0 0 1 0 0" "32 32 32 0 0 0 1 1 0 0" "64 32 32 0 0 0 0 1 0 4" "32 64 32 0 0 0 0 1 0 0" \
    "64 64 32 1 0 1 1 1 0 0" "32 32 64 0 0 0 0 1 0 0" "64 64 64 0 0 0 0 1 0 3" "32 128 32 0 0 0 0 1 0 0" \
    "32 32 32 0 0 0 0 1 1 0"; do
    set -- $cfg
    g++ -O1 -g -std=c++20 -pthread -Wno-attributes -fsanitize=address,undefined -DMX_BM=$1 -DMX_BN=$2 -DMX_BK=$3 -DMX_HMMA=$4 \
        -DMX_XF=$5 -DMX_SGL=$6 -DMX_DB=$7 -DMX_PF=$8 -DMX_XH=$9 -DMF_ORDER=${10} -I"$out" -o "$out/gemmx" tools/gpu/test_gemmx.cpp
    "$out/gemmx"
done
