#!/usr/bin/env bash
# Checks msl/convwin.h (std.gpu.66, `std.gpu.conv`) without a GPU: the kernel run as C++ (test_convwin.cpp) against convs in
# double, under the address sanitizer. From the repo root.
set -euo pipefail
cd "$(dirname "$0")/../.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
# the Metal-only lines, attributes and address spaces out; the threadgroup tiles shared by the group's threads
sed -e '/^#include/d' -e '/^using namespace metal;/d' -e 's/ \[\[[a-z_]*([0-9]*)\]\]//; s/ \[\[[a-z_]*\]\]//' \
    -e 's/^    threadgroup float/    static float/' tools/gpu/msl/convwin.h > "$out/convwin.cpp.h"
grep -q 'static float xs\[' "$out/convwin.cpp.h"
g++ -O1 -g -std=c++20 -pthread -fsanitize=address,undefined -I"$out" -o "$out/convwin" tools/gpu/test_convwin.cpp
"$out/convwin"
