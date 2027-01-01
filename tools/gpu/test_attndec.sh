#!/usr/bin/env bash
# Checks msl/attndec.h (the decode step's flash-decoding attention, `token.STEP_DEC`) without a GPU: `attn_dec` and
# `attn_dec_merge` run as C++ (test_attndec.cpp) against a double-precision reference at 1 to 8000 positions, for each head
# dimension, group, threadgroup shape and output the decoder uses. From the repo root. `quick` runs the cases below 2048
# positions; `asan` adds the address and undefined-behaviour sanitizers (an out-of-range read fails; slower).
set -euo pipefail
cd "$(dirname "$0")/../.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
# the Metal-only lines and address spaces out; the threadgroup arrays static, shared by the threadgroup's threads
sed -E -e '/^#include/d' -e '/^using namespace metal;/d' -e 's/^    threadgroup (float4|float) ([a-z0-9]*)\[/    static \1 \2[/' \
    -e 's/^( *)thread /\1/' -e 's/<thread /</g' tools/gpu/msl/attndec.h > "$out/attndec.cpp.h"
grep -q 'static float4 red4\[' "$out/attndec.cpp.h" && grep -q 'static float redl\[' "$out/attndec.cpp.h"
flags=(-O2)
arg=""
for a in "$@"; do
    [ "$a" = asan ] && flags=(-O1 -g -fsanitize=address,undefined)
    [ "$a" = quick ] && arg=quick
done
# HD REP NSG U NC MINR OUTH (the first is the 1.5B shape with half activations, the default)
for cfg in "128 6 2 4 32 16 1" "128 6 2 4 32 16 0" "128 6 4 2 64 8 0" "128 6 1 1 16 16 0" "128 7 2 8 8 4 0" "64 8 4 4 32 16 0" \
    "64 1 8 3 24 2 1" "256 2 4 4 32 16 0" "32 4 2 4 5 16 0" "128 1 1 1 1 16 0" "16 2 4 2 64 1 0"; do
    set -- $cfg
    g++ "${flags[@]}" -std=c++20 -Wno-attributes -DAD_HD=$1 -DAD_REP=$2 -DAD_NSG=$3 -DAD_U=$4 -DAD_NC=$5 -DAD_MINR=$6 \
        -DAD_OUTH=$7 -I"$out" -o "$out/attndec" tools/gpu/test_attndec.cpp
    "$out/attndec" $arg
done
# the SIMD-group matrix form (`attn_decm`)
for cfg in "128 6 4 2 64 4 1" "128 6 4 1 64 4 0" "128 6 1 2 32 8 0" "128 7 2 2 16 2 0" "64 8 4 2 32 4 0" "64 1 8 1 64 1 0" \
    "32 4 2 2 8 16 0" "128 1 1 2 1 16 0" "128 6 4 3 32 4 1" "64 8 4 3 20 4 0" "128 2 1 3 5 1 0"; do
    set -- $cfg
    g++ "${flags[@]}" -std=c++20 -Wno-attributes -DAD_MAT=1 -DAD_HD=$1 -DAD_REP=$2 -DAD_NSG=$3 -DAD_U=$4 -DAD_NC=$5 -DAD_MINR=$6 \
        -DAD_OUTH=$7 -I"$out" -o "$out/attndec" tools/gpu/test_attndec.cpp
    "$out/attndec" $arg
done
