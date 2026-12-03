#!/usr/bin/env bash
# What a dispatch costs on the device with no work in it (macOS, Metal). From the repository root: tools/gpu/dispatch/run.sh
set -euo pipefail
cd "$(dirname "$0")/../../.."
./ail run tools/gpu/dispatch/bench.ail
