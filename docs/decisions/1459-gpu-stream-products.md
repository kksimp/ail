# 1459. The float products in short runs of loads a thread (std.gpu.52)

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-02
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer set the target of passing mlx-lm's GPU decode (12.0 ms a token on the M2)
- **Topic:** 13 — GPU
- **Spec rules:** [std.gpu.52](../spec/std-gpu.md), [std.gpu.50](../spec/std-gpu.md)
- **Relates to:** [ADR 1448](1448-gpu-fast-float-product.md), [ADR 1456](1456-gpu-token-overhead.md)

## Context

A float-mode token with half-precision activations took 12.98 ms on the M2 (1.5B shape, position 255), mlx-lm 12.0 ms. ail-llm's
profile (issue 2099) put the large products at 71 to 79 GB/s, and its pure read probe on the same machine reached 98.5 GB/s with
many threads each making a short run of loads (8 a thread); long runs a thread and unrolled loads cost 10 GB/s or more. The token's
`gemv_u4h` has a lane read a whole 64-column group of each of its rows (two 128-bit loads a row) and loop over the row's groups,
so on a row of 1,536 columns 8 of the 32 lanes are idle and on the down product (8,960 columns) a lane makes 4 to 5 iterations of
8 loads.

## Decision

`Decoder.step` with half-precision activations runs its products in a **stream form** (`quant.gemv_s_pipeline`,
`quant.gemv_s_job`, `tools/gpu/msl/gemvs.h`; `token.STEP_STREAM`, in `STEP_DEFAULT`). A lane reads `lb` bytes (4, 8 or 16; one
load) of each of its `rps` rows an iteration, the 32 lanes a contiguous `32 * lb` bytes of each row; `ks` SIMD groups of a
threadgroup of `nsg` split the same rows (each every `ks`-th stretch) and add their four sums in threadgroup memory. No unrolling.
The shape of each product class is the best of `tools/gpu/layer/streambench.ail` on the M2, cold (each matrix in enough copies
that a run reads from memory), as a chain of dependent dispatches:

| product | shape (lb, rps, nsg, ks) | gemv_u4h | stream form |
|---|---|---|---|
| head, 151,936 x 1,536 | 8, 4, 4, 4 | 1,685 us, 77.9 GB/s | 1,412 us, 93.0 GB/s |
| gate and up, 17,920 x 1,536 | 4, 4, 8, 1 | 229 us, 67.7 GB/s | 195 us, 79.3 GB/s |
| down, 1,536 x 8,960 | 16, 2, 8, 8 | 123 us, 63.2 GB/s | 99 us, 78.1 GB/s |
| q, k, v (and o), 2,048 x 1,536 | 8, 1, 8, 1 | 44.9 us, 39.4 GB/s | 29.0 us, 61.0 GB/s |

Every shape of the sweep gave `gemv_u4h`'s outputs within 1e-3 of the largest.

## Measured (M2, 1.5B shape, 28 layers, position 255, half activations, `overheadbench token 255 25`, interleaved)

| | ms a token, median |
|---|---|
| `step_with` 0 | 14.38 |
| Default before (big chunks, spin, 128-bit attention sum, register argmax, one-job attention) | 13.05 |
| + the stream products (first shapes: 8, 4, 4, 1 and down 16, 2, 8, 4) | 11.96 |
| + the stream products in the shapes of the table above (`step`'s default) | 11.64 (min 11.49) |

The stream products give the same token; the logits differ from the other products' by at most 3.05e-4 of the largest (2.56e-4 in the final shapes), no NaN.

## Consequences

- The float mode's sums were already in the GPU's own order (std.gpu.52); the stream form is another such order. The integer
  modes stay the exact options. `tests/cases/std_gpu_token.ail` checks the default against the products without the stream form
  at 59 lengths of the cache, within the float mode's error, and `gemv_s` alone in four shapes against exact values.
- K-quant matrices (std.gpu.53) keep their own products; the stream form is for the MLX 4-bit format.

## Rejected alternatives

- **Keeping `gemv_u4h` and tuning only its shape** (rows a SIMD group, SIMD groups a threadgroup): its best shapes were already in
  use (ADR 1448); the loss is the length of a lane's run and the idle lanes, which a shape does not change.
- **Unrolled loads** (several iterations' loads in flight a lane): 10 to 15 GB/s slower in `gemvbench` and in ail-llm's probe.
- **Folding the norms and SwiGLU into the products** to remove dispatches: measured slower in ADR 1456; a dispatch boundary costs
  about 4 us in a token, the products' reads far more.
- **One shape for every class**: the best shapes differ (the down product wants its 8,960 columns split across 8 SIMD groups, the
  q, k, v product one row a SIMD group); the sweep has no shape near the best of every class.
