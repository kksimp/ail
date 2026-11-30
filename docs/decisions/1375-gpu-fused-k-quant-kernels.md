# 1375. Fused dot and fold kernels for the K formats on Metal

- **Status:** Accepted (slice 1)
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** GPU
- **Spec rules:** std.gpu.39 ([std-gpu.md](../spec/std-gpu.md))
- **Extends:** [ADR 1371](1371-gpu-fused-fold-kernels.md), [ADR 1364](1364-gpu-k-quant-kernels.md), [ADR 1369](1369-gpu-f32-profile.md)

## Context

ADR 1371 fuses the integer dot and the f32 fold for MLX 4-bit, Q4_0, Q8_0 and Q4_K, so a decode step writes one `f32` a row and no
integer sums. The other K formats (Q6_K, Q5_K, Q3_K, Q2_K; ADR 1364 has their block kernels) need the same for GGUF files that use them
(Q6_K is the output head of a Q4_K_M file).

## Decision

`std.gpu.quant` gets `fused_q6_k_pipeline`, `fused_q5_k_pipeline`, `fused_q3_k_pipeline`, `fused_q2_k_pipeline` and `fused_k_job` (std.gpu.39). The
kernels are `tools/gpu/msl/fused32k.h`, after `fused32.h` and `fold32.h` (the shared term `fold32_term`), generated into
`FUSED32K_MSL` by `tools/gpu/gen_quant_msl.py`. All four fold with mode 4 of `fold32_term`, `sx * (s * float(a0) - b * float(a1))`, a
super-block a group:

- Q5_K and Q2_K: `a0` is `sumi` and `a1` is `summs`, `s` is `d` and `b` is `dmin`, as for Q4_K (std.gpu.37).
- Q6_K and Q3_K: the scales are per group of 16 columns (signed 8-bit; 6-bit minus 32), so `a0` is the sum over the 16 groups of
  scale times the group sum (the group sums of `block_q6_k` and `block_q3_k`, type.bytes.34), `a1` is 0 and `s` is `d`. `b * 0.0` is
  0 for a finite `b`, so the term is `sx * (s * float(a0))`; `bi` points at `d` too, so `b` is finite. No change to `fold32_term`
  or `Ops32.fold` is needed.

`d` is at the end of a Q6_K (208), Q3_K (108) and Q2_K (80, `dmin` at 82) block, so the job's `FoldScales` offsets count 16-bit halves from there
(`soff = r0 * groups * bsz / 2 + d / 2`, `sgrp = bsz / 2`). A round is 4 super-blocks of 8 threads each, as `fold_q4_k` does: thread `t`
decodes its 32 weights and its scales once into registers, then dots them against each lane, and the 8 integer partials of a block
add exactly in threadgroup memory before the term is formed. The terms add in block order from 0.0f, so the result equals
`Ops32.fold` of the block kernels' sums, bit for bit.

`tools/gpu/test_fused32.cpp` runs the four kernels as C++ against `fold_f32` of integer sums computed from ggml's `dequantize_row_*`
loops and scale unpacking (kmask words for Q3_K), all lane counts, both scale formats, 5,874 outputs equal; a mutated scale shift or
bias fails it. `tests/cases/std_gpu_fused_k.ail` compares the GPU with the CPU on a Mac, and `tools/perfbench/micro/gpu_fused_k.ail` times the
kernels chained 16 to a `run_all`, with the block kernel alone beside them.

## Rejected alternatives

- **A new fold mode for per-group scales:** it would change `fold32_term`, `fold_f32` and `Ops32.fold`, which the fused lane owns, to
  do what an exact integer weighted sum and mode 4 already do.
- **The kernels in `fused32.h`:** the fused lane edits that file; a new header has no merge conflicts.

## Consequences

Unmeasured on a GPU until the Mac run. One threadgroup of 32 threads a row; a multi-row form waits for the numbers.
