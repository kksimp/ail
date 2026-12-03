#!/usr/bin/env bash
# The one-token products alone on this Mac's GPU, token kernel against the SIMD-group product: tools/gpu/prod/run.sh [qkv o gu down head]
set -euo pipefail
cd "$(dirname "$0")/../../.."
./ail run tools/gpu/prod/prod.ail "$@"
