#!/usr/bin/env bash
# The Q4_K and Q6_K float products alone on this Mac's GPU: tools/gpu/kbench/run.sh [qkv o gu down head]
set -euo pipefail
cd "$(dirname "$0")/../../.."
./ail run tools/gpu/kbench/kbench.ail "$@"
