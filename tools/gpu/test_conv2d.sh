#!/usr/bin/env bash
# Checks msl/conv2d.h (std.gpu.69, the 2-D product of `std.gpu.conv`) without a GPU: the kernel run as C++ (test_conv2d.cpp)
# against convolutions in double, for every kind and tile std.gpu.conv compiles, in the Metal form and in the one
# std.gpu.msl translates, under the address sanitizer. From the repo root.
set -euo pipefail
cd "$(dirname "$0")/../.."
python3 -I tools/gpu/gen_conv_msl.py --check
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
python3 -I tools/gpu/gen_conv_msl.py --text2d | sed -e '/^#include/d' -e '/^using namespace metal;/d' -e '/_Pragma/s/_Pragma.*//' \
    -e 's/<thread /</g' -e 's/^    threadgroup \(half\|float\) \([a-z]*\)\[/    static \1 \2[/' > "$out/conv2d.cpp.h"
[ "$(grep -c '^    static ' "$out/conv2d.cpp.h")" = 5 ]
for kind in "0 0" "1 0" "0 1" "1 1"; do
    read -r f32 half <<<"$kind"
    for tile in "32 64 0" "32 64 1" "64 32 0" "64 32 1" "128 128 1 1" "256 32 1 1" "64 64 1 1" "128 64 1 1" "64 64 1 0 32" "64 128 1 0 32" "128 64 1 0 16"; do
        read -r bm bn sg plain ck <<<"$tile"
        [ "$half" = 1 ] && [ "${plain:-0}" = 1 ] && continue
        # tensor cores: f32 weights only with `half`, f16 ones without it as `split`
        coop=$((${ck:-0} > 0))
        [ "$half$f32$coop" = 011 ] && continue
        split=$((coop * (1 - half)))
        g++ -O1 -g -std=c++20 -pthread -Wno-attributes -fno-strict-aliasing -fsanitize=address,undefined -DDN_F32=$f32 \
            -DDN_HALF=$half -DDN_BM=$bm -DDN_BN=$bn -DDN_SG=$sg -DDN_PLAIN=${plain:-0} -DDN_COOP=$coop -DDN_CK=${ck:-32} -DDN_SPLIT=$split -Itools/gpu -I"$out" -o "$out/conv2d" tools/gpu/test_conv2d.cpp
        "$out/conv2d"
    done
done
