# 1711. Every GGUF format of the prefill in the MLX-shaped product

- Status: Accepted
- Date: 2026-12-23
- Decided by: AI (delegated, ADR 0076)

## Context

On Metal a `Prefiller` runs MLX 4-bit weights through `gemm_mx` (ADR 1468, 1476, 1477), which on an M2 made whole prompts about 1.2x
faster than `gemm_u4f`, with the residual and the SwiGLU added inside the products for another 8.5%. GGUF weights got none of it:
Q4_K and Q6_K ran on `gemm_k_pipeline`, the older tile, and every other format on `KQuant.block_at`, a scalar loop of 8 tokens
a threadgroup with no SIMD-group matrices.

## Decision

std.gpu.55 is amended:

- `GemmX.fmt` takes Q2_K, Q3_K, Q4_K, Q5_K, Q6_K, F16, BF16, Q4_0, Q4_1, Q5_0 and Q5_1 beside Q8_0, with `gemm_x_job_k` as the job and
  `gemm_x_block` naming the formats. Each thread unpacks 16 weights a step into the half-precision tile, so one tile shape
  rule (`bn * bk` 2048) covers all formats, and the products, stores and epilogues are the ones the MLX weights use.
- A gated product takes gate and up as two buffers, since a GGUF file holds two tensors: mapped files stay without a copy.
- A `Prefiller` on Metal runs GGUF products of more than 16 tokens this way by default, the head's too; `AIL_GPU_GEMM_KQ=0` turns it off.

std.gpu.51 is amended: `submit`, the pass of every batch of a prompt whose next token is not wanted, stops in the last layer once its
keys and values are written, as nothing reads that layer's output. On a model of 28 layers it leaves out about 3% of the work, for
MLX weights too, on every device. mlx-lm gets the same from lazy evaluation. (`AIL_GPU_PREFILL_LAST=1` runs the layer, for timing.)

`tools/gpu/test_gemmx.sh` runs each format's kernel as C++ against a separate decoder in double precision (five shapes a format, with
the epilogues).

On an 8 GB M2 (2026-12-24, a 1.5B model, prompt tokens a second): Q4_K_M went from 379 to 430 at 77 tokens; the longer prompts gained
about 1.3x, on a Mac whose speed drifted, so those are being repeated. MLX 4-bit gained 3% (763 to 788 at 761 tokens, 740 to 765 at
3,183), steady to 1%. The next tokens are the same. Kernels alone (`tools/gpu/layer/kxbench.ail`): Q4_K 1.19x, Q6_K 1.10x, the other
ten formats 3.2 to 3.9x.

## Rejected alternatives

- Copying GGUF weights to one half-precision or 4-bit layout at load: it doubles or more the memory of a mapped model, and ADR 1688
  measured under 6% for Q8_0 weights already unpacked.
- SIMD-group matrices added to `block_at` with its tile of 8 tokens: a second product to tune for each format, with no epilogues.
