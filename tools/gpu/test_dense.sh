#!/usr/bin/env bash
# Checks msl/dense.h (std.gpu.68, `std.gpu.dense`) without a GPU: its kernels run as C++ (test_dense.cpp) against
# double-precision references, for every kind and tile std.gpu.dense compiles, in the Metal form and in the one std.gpu.msl
# translates, under the address sanitizer. From the repo root.
set -euo pipefail
cd "$(dirname "$0")/../.."
python3 -I tools/gpu/gen_dense_msl.py --check
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
# the Metal-only lines and address spaces out; threadgroup memory as static arrays shared by the group's threads
python3 -I tools/gpu/gen_dense_msl.py --text | sed -e '/^#include/d' -e '/^using namespace metal;/d' -e '/_Pragma/s/_Pragma.*//' -e 's/<thread /</g' \
    -e 's/^    threadgroup \(half\|float\) \([a-z]*\)\[/    static \1 \2[/' > "$out/dense.cpp.h"
[ "$(grep -c '^    static ' "$out/dense.cpp.h")" = 8 ]
for kind in "0 0 0" "0 0 1" "1 0 0" "1 0 1" "0 1 0" "1 1 1"; do
    read -r bf16 half gelu <<<"$kind"
    for tile in "32 64 2 0" "32 64 2 1" "8 128 1 0" "8 128 1 1" "128 128 2 1 1" "64 64 2 1 1" "32 32 2 1 1" "32 64 2 1 0 1" "64 64 2 1 0 1" "64 128 2 1 0 1" "128 128 2 1 0 1"; do
        read -r bm bn wm sg plain coop <<<"$tile"
        [ "$half" = 1 ] && [ "${plain:-0}" = 1 ] && continue
        [ "$half$bf16" = 01 ] && [ -n "$coop" ] && continue
        # f32 sums with f16 weights: activations as two halves
        pair=$((${coop:-0} * (1 - half)))
        g++ -O1 -g -std=c++20 -pthread -Wno-attributes -fno-strict-aliasing -fsanitize=address,undefined -DDN_BF16=$bf16 \
            -DDN_HALF=$half -DDN_GELU=$gelu -DDN_BM=$bm -DDN_BN=$bn -DDN_WM=$wm -DDN_SG=$sg -DDN_PLAIN=${plain:-0} -DDN_COOP=${coop:-0} -DDN_PAIR=$pair -Itools/gpu -I"$out" -o "$out/dense" \
            tools/gpu/test_dense.cpp
        "$out/dense"
    done
done
