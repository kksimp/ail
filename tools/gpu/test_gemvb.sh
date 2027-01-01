#!/usr/bin/env bash
# Checks the SIMD-group lanes of every integer GGUF format (std.gpu.53: msl/gemvb.h and the stream lanes of msl/gemvk.h) without
# a GPU: run as C++ (test_gemvb.cpp) against double-precision sums, under the address sanitizer. From the repo root.
set -euo pipefail
cd "$(dirname "$0")/../.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
for h in gemvk gemmb gemvb; do
    sed -e '/^#include/d' -e '/^using namespace metal;/d' -e '/^#pragma METAL/d' -e 's/<thread /</g' -e 's/\bthread float/float/g' "tools/gpu/msl/$h.h" > "$out/$h.cpp.h"
done
fail=0
while read -r f fn bn bb lane pb rps; do
    g++ -O1 -g -std=c++20 -pthread -Wno-attributes -fsanitize=address,undefined -fno-sanitize=alignment -DFMT=$f -DFN=$fn -DBN=$bn -DBB=$bb -DLANE=$lane \
        -DPB=$pb -DRPSN=$rps -I"$out" -Itools/gpu -o "$out/t" tools/gpu/test_gemvb.cpp
    "$out/t" || fail=1
done <<'LIST'
q8_0 8 32 34 gk8_32_lane_1 1 1
q8_0 8 32 34 gk8_16_lane_4 2 4
q8_0 8 32 34 gk8_8_lane_8 4 8
q4_0 40 32 18 gkb_q4_0_lane_1 1 1
q4_0 40 32 18 gkb_q4_0_lane_2 1 2
q4_0 40 32 18 gkb_q4_0_lane_4 1 4
q4_1 41 32 20 gkb_q4_1_lane_1 1 1
q4_1 41 32 20 gkb_q4_1_lane_2 1 2
q4_1 41 32 20 gkb_q4_1_lane_4 1 4
q5_0 50 32 22 gkb_q5_0_lane_1 1 1
q5_0 50 32 22 gkb_q5_0_lane_2 1 2
q5_0 50 32 22 gkb_q5_0_lane_4 1 4
q5_1 51 32 24 gkb_q5_1_lane_1 1 1
q5_1 51 32 24 gkb_q5_1_lane_2 1 2
q5_1 51 32 24 gkb_q5_1_lane_4 1 4
mxfp4 48 32 17 gkb_mxfp4_lane_1 1 1
mxfp4 48 32 17 gkb_mxfp4_lane_2 1 2
mxfp4 48 32 17 gkb_mxfp4_lane_4 1 4
q5_k 5 256 176 gkb_q5_k_lane_1 8 1
q5_k 5 256 176 gkb_q5_k_lane_2 8 2
q5_k 5 256 176 gkb_q5_k_lane_4 8 4
q3_k 3 256 110 gkb_q3_k_lane_1 8 1
q3_k 3 256 110 gkb_q3_k_lane_2 8 2
q3_k 3 256 110 gkb_q3_k_lane_4 8 4
q2_k 2 256 84 gkb_q2_k_lane_1 8 1
q2_k 2 256 84 gkb_q2_k_lane_2 8 2
q2_k 2 256 84 gkb_q2_k_lane_4 8 4
q6_k 6 256 210 gk6bs_lane_1 8 1
q6_k 6 256 210 gk6bs_lane_4 8 4
q6_k 6 256 210 gk6bs_lane_8 8 8
q4_k 4 256 144 gk4qs16_lane_1 8 1
q4_k 4 256 144 gk4qs32_lane_4 4 4
q4_k 4 256 144 gk4qs32_lane_8 4 8
LIST
exit $fail
