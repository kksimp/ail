#!/usr/bin/env bash
# Metal before and after kksimp/ail#2988: std.gpu.dense and the 2-D product, built with the std of the merge base and with this one,
# run in turn. Not for merge. From the repository root: bash tools/job2988/mac.sh
set -euo pipefail
cd "$(dirname "$0")/../.."
base=ccd17f54f5c067318f88f8fdcf48877c7830fde1
out=$(mktemp -d)
restore() { git checkout -q HEAD -- std/gpu/dense.ail std/gpu/conv.ail; rm -rf "$out"; }
trap restore EXIT
for c in std_gpu_dense std_gpu_conv2d; do
    ./ail run "tests/cases/$c.ail" | diff - "tests/cases/$c.out" && echo "ok $c"
done
build() { for b in densebench conv2dbench; do ./ail build "tools/gpu/layer/$b.ail" -o "$out/$b-$1"; done; }
build after
git show "$base:std/gpu/dense.ail" > std/gpu/dense.ail
git show "$base:std/gpu/conv.ail" > std/gpu/conv.ail
build before
for round in 1 2 3; do
    for b in densebench conv2dbench; do
        for side in before after; do
            echo "=== $b $side $round"
            "$out/$b-$side"
        done
    done
done
echo "JOB OK $(git rev-parse --short HEAD)"
