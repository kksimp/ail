#!/usr/bin/env bash
# Checks msl/gemmx.h (std.gpu.55's MLX-shaped float batched product, `gemm_mx`) without a GPU: the kernel run as C++
# (test_gemmx.cpp) against a double-precision product, for each tile shape and option the Prefiller and the benchmark use,
# under the address sanitizer. From the repo root.
set -euo pipefail
cd "$(dirname "$0")/../.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
# the Metal-only lines and address spaces out; the tiles as static arrays shared by the threadgroup's threads
sed -e '/^#include/d' -e '/^using namespace metal;/d' -e 's/<thread /</g' -e 's/^            thread //' -e 's/^    threadgroup \(MX_XT\|half\) \([a-z]*\)\[/    static \1 \2[/' \
    tools/gpu/msl/gemmx.h > "$out/gemmx.cpp.h"
grep -q 'static MX_XT xs\[' "$out/gemmx.cpp.h" && grep -q 'static half ws\[' "$out/gemmx.cpp.h"
build() { # BM BN BK HMMA XF SGL DB PF XH ORDER WM GLU OH RES [more g++ flags] -> $out/gemmx
    g++ -O1 -g -std=c++20 -pthread -Wno-attributes -fsanitize=address,undefined -DMX_BM=$1 -DMX_BN=$2 -DMX_BK=$3 -DMX_HMMA=$4 \
        -DMX_XF=$5 -DMX_SGL=$6 -DMX_DB=$7 -DMX_PF=$8 -DMX_XH=$9 -DMF_ORDER=${10} -DMX_WM=${11} -DMX_GLU=${12} -DMX_OH=${13} \
        -DMX_RES=${14} "${@:15}" -I"$out" -o "$out/gemmx" tools/gpu/test_gemmx.cpp
}
# BM BN BK HMMA XF SGL DB PF XH ORDER WM GLU OH RES
for cfg in "32 32 32 0 0 0 0 1 0 0 2 0 0 0" "32 32 32 0 0 0 0 0 0 0 2 0 0 0" "32 32 32 1 0 0 0 1 0 0 2 0 0 0" \
    "32 32 32 1 0 1 0 1 0 0 2 0 0 0" "32 32 32 0 1 0 0 1 0 0 2 0 0 0" "32 32 32 0 0 0 1 1 0 0 2 0 0 0" \
    "64 32 32 0 0 0 0 1 0 4 2 0 0 0" "32 64 32 0 0 0 0 1 0 0 2 0 0 0" "64 64 32 1 0 1 1 1 0 0 2 0 0 0" \
    "32 32 64 0 0 0 0 1 0 0 2 0 0 0" "64 64 64 0 0 0 0 1 0 3 2 0 0 0" "32 128 32 0 0 0 0 1 0 0 2 0 0 0" \
    "32 32 32 0 0 0 0 1 1 0 2 0 0 0" \
    "32 128 32 0 0 0 0 1 0 0 1 0 0 0" "32 64 32 1 0 1 0 1 0 4 1 0 0 0" "64 32 32 0 0 0 0 1 0 0 4 0 0 0" \
    "64 64 32 0 0 0 0 1 0 0 2 0 0 0" "32 128 32 0 0 0 0 1 1 0 1 0 0 0" \
    "32 64 32 0 0 0 0 1 0 0 2 1 0 0" "32 128 32 0 0 0 0 1 0 3 1 1 1 0" "64 64 32 1 0 1 0 1 0 0 2 1 1 0" \
    "32 32 32 0 0 0 0 1 0 0 2 1 0 0" "32 64 32 0 0 0 0 1 0 0 2 0 0 1" "32 128 32 0 0 0 0 1 1 0 1 0 0 1" \
    "64 64 32 1 0 0 0 1 0 0 2 1 0 0" "64 64 32 1 0 0 0 1 0 0 2 0 0 1" "32 64 32 0 0 0 0 1 0 0 1 1 0 0" \
    "8 64 64 0 0 0 0 1 0 0 1 0 0 0" "8 64 64 0 0 0 0 1 1 0 1 1 1 0" "8 64 64 0 0 0 0 1 1 0 1 0 0 1" \
    "16 64 32 0 0 0 0 1 0 0 1 0 0 0" "16 64 32 0 0 0 0 1 1 0 1 1 1 0" "16 64 32 1 0 0 0 1 1 0 1 0 0 1"; do
    build $cfg
    "$out/gemmx"
done
# the tile of long runs, 256 threads
for cfg in "64 128 64 1 0 0 0 0 0 0 2 0 0 0" "64 128 64 1 0 0 0 0 0 0 2 1 0 0" "64 128 64 1 0 0 0 0 0 0 2 0 0 1"; do
    build $cfg -DMX_NT=256
    "$out/gemmx"
done
# Q8_0 weights (MX_FMT 8, kksimp/ail#2901): the tile shapes the benchmark times, each thread 8, 16 or 32 weights a step
for cfg in "32 32 32 0 0 0 0 1 0 0 2 0 0 0" "32 64 32 0 0 0 0 1 0 0 2 0 0 0" "64 64 32 1 0 1 0 1 0 0 2 0 0 0" \
    "64 64 64 0 0 0 0 1 0 3 2 0 0 0" "32 128 32 0 0 0 0 1 0 0 1 0 0 0" "64 64 32 0 1 0 0 1 0 0 2 0 0 0" \
    "64 64 32 1 0 0 0 1 0 0 2 0 0 1" "32 64 32 0 0 0 0 1 0 0 2 1 0 0"; do
    build $cfg -DMX_FMT=8
    "$out/gemmx"
done
# The other GGUF formats (`GemmX.fmt`): the Prefiller's shapes, plain, with the residual and with the SwiGLU of two matrices
for fmt in 2 3 4 5 6 16 17 40 41 50 51; do
    for cfg in "32 64 32 0 0 0 0 1 0 0 2 0 0 0" "64 64 32 1 0 0 0 1 0 0 2 0 0 1" "32 64 32 0 0 0 0 1 0 0 1 1 0 0" \
        "64 64 32 1 0 0 0 1 0 0 2 1 0 0" "32 32 64 0 0 0 0 0 0 0 2 0 0 0" "64 64 32 1 0 0 0 0 0 0 2 0 0 0" \
        "64 64 32 1 0 0 0 0 0 0 2 0 0 1" "64 64 32 1 0 0 0 0 0 0 2 1 0 0" "32 64 32 1 0 0 0 0 0 0 2 0 0 1" \
        "16 64 32 1 0 0 0 0 0 0 1 0 0 0" "16 64 32 1 0 0 0 0 0 0 1 0 0 1" "16 64 32 1 0 0 0 0 0 0 1 1 0 0"; do
        build $cfg -DMX_FMT=$fmt
        "$out/gemmx"
    done
    # tiles with 32 weights a thread, and with 256 threads
    build 64 64 64 1 0 0 0 0 0 0 2 0 0 1 -DMX_FMT=$fmt
    "$out/gemmx"
    for cfg in "64 128 32 1 0 0 0 0 0 0 2 1 0 0" "64 128 64 1 0 0 0 0 0 0 2 0 0 0" \
        "64 128 64 1 0 0 0 0 0 0 2 1 0 0" "64 128 64 1 0 0 0 0 0 0 2 0 0 1"; do
        build $cfg -DMX_FMT=$fmt -DMX_NT=256
        "$out/gemmx"
    done
    # the tiles of whole 8 x 8 blocks (MX_CB)
    for cb in 1 2; do
        build 64 64 32 1 0 1 0 0 0 0 2 0 0 1 -DMX_FMT=$fmt -DMX_CB=$cb
        "$out/gemmx"
        build 32 64 32 1 0 1 0 0 0 0 2 1 0 0 -DMX_FMT=$fmt -DMX_CB=$cb
        "$out/gemmx"
    done
done
# The fused epilogues' bits: the plain kernel's outputs followed by `swiglu_tok_f32` (in f32, no fused multiply-add) and by
# `add_f32` against the kernels with MX_GLU (f32 and half outputs) and MX_RES, on one case
build 32 64 32 0 0 0 0 1 0 0 2 0 0 0
MX_DUMP="$out/plain2" MX_DUMP_ROWS=192 "$out/gemmx"
MX_DUMP="$out/plain1" MX_DUMP_ROWS=96 "$out/gemmx"
build 32 64 32 0 0 0 0 1 0 0 2 1 0 0
MX_DUMP="$out/glu" MX_DUMP_ROWS=96 "$out/gemmx"
build 32 128 32 0 0 0 0 1 0 0 1 1 1 0
MX_DUMP="$out/gluh" MX_DUMP_ROWS=96 "$out/gemmx"
build 64 64 32 0 0 0 0 1 0 0 2 0 0 1
MX_DUMP="$out/res" MX_DUMP_ROWS=96 "$out/gemmx"
python3 -I tools/gpu/test_gemmx_bits.py "$out" 45 96
