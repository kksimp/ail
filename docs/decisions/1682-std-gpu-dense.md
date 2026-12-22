# 1682. `std.gpu.dense`: products over f16 and bf16 weights on the GPU

- **Status:** Accepted (experimental)
- **Date:** 2026-12-22
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 17 — Standard library; GPU
- **Spec rules:** `std.gpu.68` ([std-gpu.md](../spec/std-gpu.md))

## Context

Speech, image and music models are shipped as f16 or bf16 weights with no quantised copy (kksimp/ail#2784). std.gpu's
fast products read 4- to 8-bit formats, and `conv_win_f32` (std.gpu.67) takes f32 weights only: widening a 1.6 GB speech
model doubles it, on an 8 GB machine. So Whisper runs on the CPU. Full attention is already in `std.gpu.dit`
(std.gpu.66), and `Job.offs` and `run_all` already keep activations on the device.

## Decision

1. A module `std.gpu.dense` with one product kernel, `dense_gemm`, compiled per `Kind`: `bf16`, `gelu`, `half`. By default it
   computes in f32: weights widen exactly and activations are not rounded. `half` opts into half-precision tiles.
2. The weights start at any 16-bit number of their buffer (`Shape.wat`). A whole model file can then be one no-copy buffer
   (`map_range` from 0, std.gpu.54) whatever alignment its tensors have; `Job.offs` needs multiples of 256.
3. The tile is `gemm_mx`'s (std.gpu.55), 32 tokens by 64 rows by 32 columns, with a second one of 8 tokens by 128 rows that
   `job` takes for 2 to 8 tokens.
4. One source, two forms: element loads of the fragments on Metal, `simdgroup_load` for Vulkan and CUDA (std.gpu.61).
5. The erf GELU is fused into the product and is a job of its own. It is `max(x, 0) - |x| P(|x|) exp(-x * x / 2)`, one
   formula for every `x`, with a polynomial in `1 / (1 + 0.19 |x|)` fitted for this kernel, good to `1e-7 max(1, |x|)`.
6. `probs` writes one head's softmax weights. A caller that wants several heads queues one job for each.
7. `Shape.add` adds the result to what `out` holds: a transformer layer ends two products in a residual, and a separate pass
   for each would need a scratch buffer. It is a constant of the job, so it compiles nothing more.
8. One token takes a kernel of its own, `dense_gemv`, chosen by `job`: a decoder reads every weight once a token, so memory's
   speed is the limit and a tile only gets in its way. It is the stream form of [ADR 1459](1459-gpu-stream-products.md), 8 SIMD
   groups sharing 2 rows, 8 numbers a load, the best all round of a sweep of 14 shapes. Always f32: the arithmetic is free.

## Rejected alternatives

- **Add it to `std.gpu.dit`.** Those kernels are plain threadgroup code for one family of models; this product needs
  SIMD-group matrices and compiles once a kind.
- **A weight format in `conv_win_f32`.** Its window reads and scalar sums suit short kernels, not 5,120 columns by 1,500 tokens.
- **Rounding activations by default**, as the quantised products do. The issue asks for f32, and a diffusion model's
  activations can pass 65504; `half: true` is one word for a model that was run in f16 anyway.
- **bf16 weights always in a half tile.** Exact only for magnitudes from 2^-14 (a half has the digits but not the range).
- **Returning weights from the attention kernel itself.** It streams its softmax and never holds normalised weights.
- **A list of heads in one `probs` job.** One more buffer and layout to explain, to save a few dispatches in a pass.

## Measured

M2, quiet, 2026-12-22, `tools/gpu/layer/densebench.ail`, best of 5. A layer is the six products of a speech encoder's (four of 1280 x 1280, then
1280 to 5120 with the GELU and back) over 1,500 tokens.

| Product | ms a layer |
|---|---|
| f16 | 35.34 |
| f16, `half` | 34.93 |
| bf16 | 42.89 |
| bf16, `half` | 35.91 |
| `conv_win_f32`, weights widened to f32, no GELU, 64 x 64 tiles (`AIL_GPU_CONV_TILE=64`) | 71.55 |
| the same with 128 x 128 tiles, its default at the time | 934.02 |

So the f16 product is twice as fast as the f32 one at that kernel's better tile, on half the memory; the 128 x 128 tile's time says how
bad it was on the M2 before its loops were unrolled. The default on Metal is now 64 x 128, not timed here. `half` buys f16 weights nothing worth its rounding there.

The whole window of 32 such layers, with norms, residuals and `attn_flash_mx` over every position, takes 1,300 ms.

One decoder token, f16 weights, `tools/gpu/layer/decbench.ail`, best of 5. Two tokens take the 8-token tile, as one did before:

| Rows x columns | 1 token, ms | 2 tokens, ms |
|---|---|---|
| 1280 x 1280 | 0.060 | 0.125 |
| 5120 x 1280 | 0.168 | 0.234 |
| 1280 x 5120 | 0.169 | 0.424 |
| 51866 x 1280 | 1.685 | 2.205 |

A whole decoder token (4 such layers with self and cross attention, no GELU, then the logits) takes 4.75 ms; it took 8.19 ms when one
token used the tile.

RTX 3070 (CUDA, Windows, driver 621.47), 2026-12-22, `densebench.ail` at 04d847f3, milliseconds a layer:

| Product | 1,500 tokens | 32 tokens | 8 tokens | 1 token |
|---|---|---|---|---|
| f16 | 25.73 | 1.400 | 2.095 | 0.229 |
| bf16 | 22.86 | 1.409 | 2.076 | 0.221 |
| f16, `half` | 12.37 | 1.196 | 1.670 | 0.218 |
| bf16, `half` | 12.37 | 1.199 | 1.671 | 0.221 |
| `conv_win_f32`, weights widened to f32, no GELU, 128 x 128 tiles | 13.95 | | | |

So there the tile is the wrong one for f32 sums: it takes 1.8 times as long as the plain 128 x 128 tile, and the 8-token tile takes longer than
a full 32-token one. Until that is fixed, `half` is the fast form on CUDA where its rounding is acceptable, and `conv_win_f32` where the
sums must be f32 and the memory for widened weights is there.
