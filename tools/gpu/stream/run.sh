#!/usr/bin/env bash
# Raw read rate of the GPU by access pattern (load width, loads in flight, bytes a thread, layout, threadgroup size):
# tools/gpu/stream/run.sh [MB]. One line a variant, GB/s of one 4-pass command buffer; "sum ok" when every variant read every word.
set -euo pipefail
cd "$(dirname "$0")/../../.."
./ail run tools/gpu/stream/stream.ail "$@"
