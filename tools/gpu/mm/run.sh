#!/usr/bin/env bash
# The variants of the integer product (tools/gpu/mm/u4i8_variants.ail) on this Mac's GPU: tools/gpu/mm/run.sh [ROWS [LANES]]
set -euo pipefail
cd "$(dirname "$0")/../../.."
./ail run tools/gpu/mm/u4i8_variants.ail "$@"
