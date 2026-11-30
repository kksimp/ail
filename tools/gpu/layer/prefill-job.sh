#!/usr/bin/env bash
# The Mac job for the GPU prefill (ADR 1370), from the repository root: tools/gpu/layer/prefill-job.sh
# 1. the cloud checks that need no Metal (replay of every plan, generated MSL up to date);
# 2. the same plans on Metal, every vector against the CPU's decode tokens (`layer.ail check`);
# 3. a model-sized prefill, checked against the CPU on a short batch, then timed on longer ones, in both digit forms.
# Prints only what is needed to judge it: a line a step, and the timing tables. Safe to run unattended (no network, no writes
# outside the temp dir).
set -uo pipefail
cd "$(dirname "$0")/../../.."
echo "== plans: replay and Metal"
tools/gpu/layer/run.sh || echo "FAILED: plans"
echo "== model-sized prefill, 3 digits then 1 digit: 8 tokens, 2 layers, checked against the CPU"
./ail run tools/gpu/layer/layer.ail prefill 40 8 2 3 verify || echo "FAILED: verify"
./ail run tools/gpu/layer/layer.ail prefill 40 8 2 1 verify || echo "FAILED: verify"
echo "== model-sized prefill timings: 28 layers, no CPU check (positions 0, batch of 8, 32, 128)"
for planes in 3 1; do
    for n in 8 32 128; do
        ./ail run tools/gpu/layer/layer.ail prefill 0 "$n" 28 "$planes" nocheck || echo "FAILED: prefill $n x $planes"
    done
done
echo "== the fused product and fold (ADR 1396): checked on 8 tokens, then timed (1 digit and 3 digits; 8, 32, 128 tokens)"
./ail run tools/gpu/layer/layer.ail prefill 40 8 2 1 verify fused || echo "FAILED: verify fused 1"
./ail run tools/gpu/layer/layer.ail prefill 40 8 2 3 verify fused || echo "FAILED: verify fused 3"
for planes in 1 3; do
    for n in 8 32 128; do
        ./ail run tools/gpu/layer/layer.ail prefill 0 "$n" 28 "$planes" nocheck fused || echo "FAILED: fused prefill $n x $planes"
    done
done
echo "== the decode token for comparison (fused1 and fused, position 255)"
./ail run tools/gpu/layer/layer.ail token 255 28 fused1 || echo "FAILED: decode fused1"
./ail run tools/gpu/layer/layer.ail token 255 28 fused || echo "FAILED: decode fused"
