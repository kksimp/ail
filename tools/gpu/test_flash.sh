#!/usr/bin/env bash
# Checks msl/flash.h (std.gpu.55's flash attention of prefill) without a GPU: the kernel run as C++ (test_flash.cpp) against
# a double-precision reference, for two head dimensions and both block sizes, under the address sanitizer. From the repo root.
set -euo pipefail
cd "$(dirname "$0")/../.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
# the Metal-only lines out; threadgroup memory as one static array (the SIMD groups run one after another)
sed -e '/^#include/d' -e '/^using namespace metal;/d' -e 's/threadgroup float smem\[/static float smem[/' -e 's/threadgroup //g' \
    tools/gpu/msl/flash.h > "$out/flash.cpp.h"
for cfg in "128 32 4" "128 64 4" "64 32 2" "64 64 8"; do
    set -- $cfg
    g++ -O1 -g -std=c++20 -pthread -Wno-attributes -fsanitize=address,undefined -DFA_D=$1 -DFA_BK=$2 -DFA_NSG=$3 \
        -I"$out" -o "$out/flash" tools/gpu/test_flash.cpp
    "$out/flash"
done
