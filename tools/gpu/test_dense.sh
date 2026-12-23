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
    -e 's/^    threadgroup \(float\|half\) \([a-z]*\)\[/    static \1 \2[/' > "$out/dense.cpp.h"
[ "$(grep -c '^    static \(float\|half\)' "$out/dense.cpp.h")" = 8 ]
for kind in "0 0 0" "0 0 1" "1 0 0" "1 0 1" "0 1 0" "1 1 1"; do
    read -r bf16 half gelu <<<"$kind"
    for tile in "64 64 2 0" "32 64 2 0" "32 64 2 1" "8 128 1 0" "8 128 1 1" "128 128 2 1 1" "64 64 2 1 1" "32 32 2 1 1"; do
        read -r bm bn wm sg plain <<<"$tile"
        [ "$half" = 1 ] && [ -n "$plain" ] && continue
        g++ -O1 -g -std=c++20 -pthread -Wno-attributes -fno-strict-aliasing -fsanitize=address,undefined -DDN_BF16=$bf16 \
            -DDN_HALF=$half -DDN_GELU=$gelu -DDN_BM=$bm -DDN_BN=$bn -DDN_WM=$wm -DDN_SG=$sg -DDN_PLAIN=${plain:-0} -DDN_UNSTEP=$((1 - sg)) -Itools/gpu -I"$out" -o "$out/dense" \
            tools/gpu/test_dense.cpp
        "$out/dense"
    done
done
# the packed products (std.gpu.71) are in every Metal build above: `dense_packed` and `dense_packed_q8` lines
# the tensor-core form: an activation as two halves, or rounded to one
for kind in "0 0" "0 1" "1 1"; do
    read -r bf16 gelu <<<"$kind"
    for tile in "64 64 32 1" "64 128 32 1" "64 128 32 0" "128 128 16 1" "64 64 16 0"; do
        read -r bm bn ck split <<<"$tile"
        g++ -O1 -g -std=c++20 -pthread -Wno-attributes -fno-strict-aliasing -fsanitize=address,undefined -DDN_BF16=$bf16 -DDN_GELU=$gelu \
            -DDN_COOP=1 -DDN_SPLIT=$split -DDN_BM=$bm -DDN_BN=$bn -DDC_CK=$ck -DDN_SG=1 -Itools/gpu -I"$out" -o "$out/dense" tools/gpu/test_dense.cpp
        "$out/dense"
    done
done
