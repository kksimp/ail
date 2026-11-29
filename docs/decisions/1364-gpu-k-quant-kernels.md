# 1364. Q6_K, Q5_K, Q3_K and Q2_K kernels on Metal in `std.gpu.quant`

- **Status:** Accepted (slice 1)
- **Date:** 2026-11-29
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** GPU
- **Spec rules:** std.gpu.24 ([std-gpu.md](../spec/std-gpu.md))
- **Extends:** [ADR 1352](1352-gpu-quant-kernels.md), [ADR 1350](1350-k-quant-block-sums.md); kksimp/ail#1698 items 4 and 5

## Context

ADR 1350 added `out.block_q6_k`, `block_q5_k`, `block_q3_k` and `block_q2_k` (type.bytes.34 and .35) on the CPU. ADR 1352 put the
Q4_0, Q8_0 and Q4_K block sums on Metal. A GGUF file with a Q6_K head or Q5_K, Q3_K and Q2_K layers needs the same on the GPU.

## Decision

`std.gpu.quant` gets `q6_k_pipeline`, `q5_k_pipeline`, `q3_k_pipeline`, `q2_k_pipeline` and the jobs `q6_k_job` etc., with the
arguments of the existing jobs (`std.gpu.16` checks apply). A thread is one (row, block, lane); the weights are read in place
from bytes as ggml lays them out, 32-bit integer math only, so the sums equal the CPU's:

- Q6_K and Q3_K write the 16 group sums (a group is 16 columns) a block to `out[((rb * 16 + g) * tw) + lane]`, the scales left
  to the caller as in type.bytes.34.
- Q5_K and Q2_K write `sumi` and `summs` to `out[(rb * 2) * tw + lane]` and the next row, as Q4_K does. Q5_K's scales are
  `get_scale_min_k4`; Q2_K's scale and min are the low and high nibbles of its 16 scale bytes.

`tools/gpu/msl-check/run.sh` runs the four kernels thread by thread in C++ against a reference decoded from ggml's
`dequantize_row_*` loops (extremes included). `tests/cases/std_gpu_quant.ail` compares the GPU with the CPU on a Mac.
`tools/perfbench/micro/gpu_kquant.ail` times them against the CPU block kernels.

This slice is the simple form, one row a thread with scalar weights; it is not tuned. The `rpt` rows-a-thread form of ADR 1352
and 16-bit lanes follow after the Mac table of `gpu_kquant.ail`.

## Rejected alternatives

- **A new module `std.gpu.kquant`:** the names, checker and loader need three registration lines; the kernels sit with their siblings.
- **Folding the scales on the device:** the CPU forms leave them to the caller for Q6_K and Q3_K, and Metal has no `double`.
- **Tuned kernels first:** a measurement on the M2 decides which form is worth the registers.

## Consequences

Unmeasured on a GPU until the Mac run. Speed, SIMD-group forms and the fold of the finished float stay open.
