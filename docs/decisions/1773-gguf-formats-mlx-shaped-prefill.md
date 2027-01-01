# 1773. Every GGUF format of the prefill in the MLX-shaped product

- Status: Accepted
- Date: 2026-12-23
- Decided by: AI (delegated, ADR 0076)
- Amended: 2026-12-31 (shapes without loads ahead)
- Amended by: [ADR 1938](1938-gguf-on-metal-side-by-side.md)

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

On an 8 GB M2 (2026-12-24, a 1.5B model, prompt tokens a second): Q4_K_M went from 379 to 430 at 77 tokens, 539
to 650 at 761 and 538 to 651 at 3,183 (llama.cpp 660, 868 and 793). MLX 4-bit gained 3% (763 to 788 at 761 tokens, 740 to 765 at
3,183), steady to 1%. The next tokens are the same. Kernels alone (`tools/gpu/layer/kxbench.ail`): Q4_K 1.19x, Q6_K 1.10x, the other
ten formats 3.2 to 3.9x.

## Rejected alternatives

- Copying GGUF weights to one half-precision or 4-bit layout at load: it doubles or more the memory of a mapped model, and ADR 1688
  measured under 6% for Q8_0 weights already unpacked.
- SIMD-group matrices added to `block_at` with its tile of 8 tokens: a second product to tune for each format, with no epilogues.

## Amendment, 2026-12-31: shapes of their own, with no loads ahead

With no knob set, products of more than 32 tokens run as 64 64 32 hmma nopf, for GGUF and MLX weights. `nopf` leaves out the
loads of the next step ahead of the products, which cost time in every shape tried with and without them. Up to 32 tokens
GGUF weights take 32 64 32 hmma nopf (not timed by itself) and MLX weights keep their shapes. `AIL_GPU_MX_WIDE` is gone:
one shape now serves every wide batch.

On the same M2, a 1.5B Q4_K_M, prompt tokens a second (three runs each, the same next 32 tokens in every shape):

| Shape | 442 tokens | 2,350 tokens |
|---|---|---|
| `mx_shape`'s (before) | 604-621 | 643-658 |
| 64 64 32 hmma nopf | 756-782 | 753-758 |
| 64 64 32 nopf | 763-781 | 757 |
| 32 64 32 nopf | 721-726 | 707-708 |
| 32 64 32 hmma sgl nopf | 678-679 | 659-663 |

A 1.5B in MLX 4-bit went from 761-762 to 822-823 at 442 tokens and from 769-771 to 789 at 2,350, with the same next tokens.
A 4B hybrid in Q6_K whose own plan makes the same products went from 190 to 247 at 467 tokens; without `nopf`, 64 64 32 gave 212 to 223.
Half fragments give the sums of float ones, since the tiles are half already (a product of two halves is exact in f32).

## Amendment, 2027-01-01: short prompts in whole tiles and a smaller one

A tile of 64 multiplies the places of a prompt's last tile that hold no token. The whole tiles of 64 are now one job, and up to 32
tokens left another with a tile of 32, or of 16 for up to 16 (`mx_runs`); more than 32 left still take a tile of 64. On the same
M2, a 1.5B, prompt tokens a second before and after: 75 tokens 408 and 500 (GGUF Q4_K_M), 452 and 581 (MLX 4-bit); 130 tokens 500
and 580, 542 and 644; 200 tokens 11 and 13% faster, 800 about 1%; the same next tokens. Rejected: 33 to 48 tokens left in a tile
of 32 and one of 16, which read 110, 170, 231 and 300 tokens 3 to 10% slower than today; and whole batches in tiles of 32 where
the last tile of 64 would be more than a quarter empty (478 and 536 at 75 tokens, 568 and 605 at 130).
