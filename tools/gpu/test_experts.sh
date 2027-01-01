#!/usr/bin/env bash
# Checks the SIMD-group kernels of the mixture-of-experts feed-forward (std.gpu.62: msl/expertss.h, and msl/gemmx.h with MX_MOE)
# and the lanes of msl/gemvb.h without a GPU: run as C++ (test_experts.cpp) against the one-thread-a-number kernels, for every
# GGUF format and the tiles std.gpu.kquant uses, under the address sanitizer. With names (`q4_k q3_k`) only those formats. From the repo root.
set -euo pipefail
cd "$(dirname "$0")/../.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
# the Metal-only lines and address spaces out; the threadgroup's arrays as static ones its threads share
for h in gemvk gemmb gemvb exact experts expertss gemmx; do
    sed -e '/^#include/d' -e '/^using namespace metal;/d' -e '/^#pragma METAL/d' -e 's/<thread /</g' -e 's/\bthread float/float/g' -e 's/^            thread //' \
        -e 's/^    threadgroup \(MX_XT\|half\|float\|int\) \([a-z]*\)\[/    static \1 \2[/' "tools/gpu/msl/$h.h" > "$out/$h.cpp.h"
done
# FMT FN BN BB LANE PB RPSN, then the tile: BM WM GLU OH XH
run() {
    g++ -O1 -g -std=c++20 -pthread -Wno-attributes -fsanitize=address,undefined -fno-sanitize=alignment -DFMT=$1 -DFN=$2 -DBN=$3 -DBB=$4 -DLANE=$5 -DPB=$6 \
        -DRPSN=$7 -DMX_FMT=$8 -DMX_MOE=$9 -DMX_BM=${10} -DMX_BN=64 -DMX_BK=32 -DMX_WM=${11} -DMX_GLU=${12} -DMX_OH=${13} -DMX_XH=${14} \
        -DMX_HMMA=${15} -I"$out" -Itools/gpu -o "$out/t$n" tools/gpu/test_experts.cpp
    "$out/t$n"
}
n=0
only="$*"
# four at a time
go() {
    case " $only " in "  " | *" $1 "*) ;; *) return ;; esac
    n=$((n + 1))
    run "$@" &
    if [ $((n % 4)) = 0 ]; then done_ok; fi
}
fail=0
done_ok() { for j in $(jobs -p); do wait "$j" || fail=1; done; }
while read -r f fn bn bb lane pb rps; do
    if [ "$fn" = 32 ]; then go $f $fn $bn $bb $lane $pb $rps 0 0 32 2 0 0 0 0; continue; fi
    go $f $fn $bn $bb $lane $pb $rps $fn 0 32 2 0 0 0 0
    go $f $fn $bn $bb $lane $pb $rps $fn 1 32 2 1 1 0 1
    go $f $fn $bn $bb $lane $pb $rps $fn 1 16 1 0 1 1 1
done <<'LIST'
f32 32 32 128 gkb_f32_lane_4 1 4
f16 16 32 64 gkb_f16_lane_4 1 4
bf16 17 32 64 gkb_bf16_lane_4 1 4
q8_0 8 32 34 gk8_32_lane_2 1 2
q4_0 40 32 18 gkb_q4_0_lane_4 1 4
q4_1 41 32 20 gkb_q4_1_lane_4 1 4
q5_0 50 32 22 gkb_q5_0_lane_4 1 4
q5_1 51 32 24 gkb_q5_1_lane_4 1 4
mxfp4 48 32 17 gkb_mxfp4_lane_4 1 4
q6_k 6 256 210 gk6bs_lane_2 8 2
q5_k 5 256 176 gkb_q5_k_lane_4 8 4
q4_k 4 256 144 gk4qs32_lane_8 4 8
q3_k 3 256 110 gkb_q3_k_lane_4 8 4
q2_k 2 256 84 gkb_q2_k_lane_4 8 4
LIST
go q8_0 8 32 34 gk8_16_lane_4 2 4 8 1 64 2 1 1 0 1
go q4_k 4 256 144 gk4qs32_lane_4 4 4 4 1 64 2 0 1 1 1
done_ok
exit $fail
