#!/usr/bin/env bash
# The whole-layer check (ADR 1353), from the repository root: tools/gpu/layer/run.sh [bench [POS]]
# With no argument: the kernels of tools/gpu/msl as C++ replay each plan of layer.ail (any host), the generated MSL in
# std/gpu/layer.ail is up to date, and, where there is Metal, the same plans run on the GPU. `bench` times a
# model-sized layer on Metal.
set -euo pipefail
cd "$(dirname "$0")/../../.."
if [ "${1:-}" = bench ]; then
    ./ail run tools/gpu/layer/layer.ail bench "${2:-255}"
    exit
fi
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
python3 tools/gpu/gen_layer_msl.py --check
c++ -O1 -std=c++17 -pthread -ffp-contract=off -o "$out/replay" tools/gpu/layer/replay.cpp
./ail run tools/gpu/layer/layer.ail dump "$out"
"$out/replay" "$out"/*.plan
./ail run tools/gpu/layer/layer.ail check
