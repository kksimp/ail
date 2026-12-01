#!/usr/bin/env bash
# The whole-layer check (ADR 1353), from the repository root: tools/gpu/layer/run.sh [bench [POS]]
# `prefill [POS [NTOK [LAYERS [PLANES [verify|nocheck]]]]]` times a model-sized prefill on Metal (ADR 1370).
# With no argument: the kernels of tools/gpu/msl as C++ replay each plan of layer.ail (any host), the generated MSL in
# std/gpu/layer.ail is up to date, and, where there is Metal, the same plans run on the GPU. `bench` times a
# model-sized layer on Metal.
set -euo pipefail
cd "$(dirname "$0")/../../.."
if [ "${1:-}" = bench ]; then
    ./ail run tools/gpu/layer/layer.ail bench "${2:-255}"
    exit
fi
if [ "${1:-}" = token ]; then
    shift
    ./ail run tools/gpu/layer/layer.ail token "$@"
    exit
fi
if [ "${1:-}" = decoder ]; then
    # tools/gpu/layer/run.sh decoder: `std.gpu.token`'s decoder against the CPU reference, bit for bit, on Metal (ADR 1438).
    ./ail run tools/gpu/layer/layer.ail decoder
    exit
fi
if [ "${1:-}" = prefill ]; then
    # tools/gpu/layer/run.sh prefill [POS [NTOK [LAYERS [PLANES [verify|nocheck]]]]]: a model-sized prefill on Metal (ADR 1370).
    # The CPU reference of a model-sized batch is slow (every token one core); use `nocheck` to only time it.
    shift
    ./ail run tools/gpu/layer/layer.ail prefill "$@"
    exit
fi
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
python3 tools/gpu/gen_layer_msl.py --check
c++ -O1 -std=c++17 -pthread -ffp-contract=off -o "$out/replay" tools/gpu/layer/replay.cpp
./ail run tools/gpu/layer/layer.ail dump "$out"
"$out/replay" "$out"/*.plan
./ail run tools/gpu/layer/layer.ail check
