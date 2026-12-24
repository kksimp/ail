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
3. On Metal the tile is `gemm_mx`'s (std.gpu.55), 32 tokens by 64 rows by 32 columns, with a second one of 8 tokens by 128 rows that
   `job` takes for 2 to 8 tokens.
4. One source: element loads of the fragments on Metal, `simdgroup_load` for Vulkan and CUDA (std.gpu.61), and there also the plain tiles
   of kksimp/ail#2988 (below).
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

So there the tile was the wrong one for f32 sums: SIMD-group products are shuffles off Metal, and it took 1.8 times as long as the plain
128 x 128 tile of `conv_win_f32`.

### Plain tiles off Metal (2026-12-22, kksimp/ail#2988)

CUDA and Vulkan now take tiles without SIMD-group matrices: 256 threads as 16 x 16, each summing its share of the tile with f32
fused multiply-adds from threadgroup memory. The same card, `densebench.ail` with each tile (`AIL_GPU_TILE`), f16 weights, milliseconds a layer:

| CUDA | 8 tokens | 32 | 64 | 128 | 256 | 512 | 1,500 |
|---|---|---|---|---|---|---|---|
| SIMD-group 32 x 64, f32 | 1.38 | 1.41 | 1.60 | 2.37 | 4.50 | 7.93 | 22.90 |
| SIMD-group 32 x 64, `half` | 1.09 | 1.19 | 1.28 | 1.58 | 2.44 | 4.49 | 12.33 |
| plain 32 x 32 | 0.91 | 0.93 | 1.47 | 2.65 | 4.63 | 8.96 | 25.69 |
| plain 64 x 64 | 1.52 | 1.51 | 1.57 | 1.81 | 2.85 | 5.28 | 13.98 |
| plain 128 x 128 | 3.05 | 3.02 | 3.09 | 3.21 | 3.44 | 4.02 | 10.06 |

| Vulkan | 8 tokens | 32 | 64 | 128 | 256 | 512 | 1,500 |
|---|---|---|---|---|---|---|---|
| SIMD-group 32 x 64, f32 | 1.24 | 1.26 | 1.43 | 2.28 | 4.18 | 7.34 | 21.01 |
| SIMD-group 32 x 64, `half` | 1.30 | 1.40 | 1.54 | 2.07 | 3.63 | 6.31 | 18.13 |
| plain 32 x 32 | 0.97 | 0.99 | 1.50 | 2.74 | 4.71 | 8.96 | 25.87 |
| plain 64 x 64 | 1.54 | 1.61 | 1.68 | 1.93 | 2.95 | 5.40 | 14.14 |
| plain 128 x 128 | 2.74 | 2.77 | 2.94 | 3.17 | 3.39 | 3.94 | 9.94 |

A large tile reads each number fewer times; a small one makes enough threadgroups of a few tokens to fill the card. So a product
takes 32 x 32 up to 64 tokens, 64 x 64 up to 256 and 128 x 128 above. Metal keeps its tiles. (`half` took its SIMD-group tile on CUDA for 33
to 256 tokens until the tensor-core tiles below.)

- **One plain tile for every product**: rejected, 128 x 128 takes three times as long as 32 x 32 for 8 tokens.
- **A 16 x 32 tile up to 16 tokens** (0.78 ms on CUDA): left out, one more pipeline to compile for 0.13 ms a layer.
- **The 64 sums of a thread cleared in one loop**: std.gpu.msl unrolls loops of up to 16 rounds, so the array stayed in memory and the CUDA
  layer took 282 ms. Two loops of 8 keep it in registers.

### Tensor cores: `half` and `split` (2026-12-22, kksimp/ail#2784)

Word times from a speech encoder moved by up to 0.08 s with `half`, so a caller that must match the CPU could not use tensor cores. `split`
multiplies an f32 activation as two halves: `hi`, its first 11 bits, taken with an integer mask, and `lo = half(x - hi)`. Both products go onto one f32
sum, so twice the tensor-core work buys 22 of 24 bits. `half` is the same kernel, `dense_coop`, with one product. It uses std.gpu.61's 16 x 16
cooperative matrices, which are tensor-core instructions under CUDA and Vulkan both.

The same card, milliseconds a layer, f16 weights, tiles as tokens x rows x columns a step:

| | 32 tokens | 64 | 128 | 256 | 512 | 1,500 |
|---|---|---|---|---|---|---|
| CUDA, f32 (plain tiles) | 1.02 | 1.62 | 2.00 | 3.19 | 4.50 | 10.11 |
| CUDA `split` 64 x 64 x 32 | 0.62 | 0.64 | 0.74 | 1.02 | 1.81 | 4.87 |
| CUDA `split` 64 x 128 x 16 | 1.04 | 1.05 | 1.09 | 1.24 | 1.53 | 4.24 |
| CUDA `split` 128 x 128 x 16 | 1.53 | 1.55 | 1.62 | 1.81 | 2.16 | 6.02 |
| CUDA `half` 64 x 64 x 32 | 0.50 | 0.53 | 0.59 | 0.77 | 1.31 | 3.60 |
| CUDA `half` 64 x 128 x 16 | 0.79 | 0.81 | 0.87 | 0.99 | 1.24 | 3.16 |
| Vulkan, f32 (plain tiles) | 1.08 | 1.67 | 2.18 | 3.25 | 4.37 | 10.99 |
| Vulkan `split` 64 x 64 x 32 | 0.68 | 0.69 | 0.76 | 0.91 | 1.66 | 4.01 |
| Vulkan `split` 64 x 128 x 16 | 1.11 | 1.29 | 1.17 | 1.32 | 1.57 | 4.22 |
| Vulkan `half` 64 x 64 x 32 | 0.54 | 0.55 | 0.58 | 0.67 | 1.06 | 2.48 |

That table takes the threadgroups row by row. Making 8 rows of tiles together, all their tokens, lets tiles that run at the same time share weights and
activations in the card's cache. Milliseconds a product of 1,500 tokens on CUDA, `split`, `rows x cols`:

| Tile, order | 1280 x 1280 | 5120 x 1280 | 1280 x 5120 | a layer |
|---|---|---|---|---|
| 64 x 128 x 16, row by row | 0.368 | 1.410 | 1.318 | 4.20 |
| 64 x 128 x 16, 8 rows | 0.346 | 1.183 | 1.242 | 3.81 |
| 64 x 128 x 32, row by row | 0.331 | 1.143 | 1.177 | 3.64 |
| 64 x 128 x 32, 8 rows | 0.336 | 1.120 | 1.178 | 3.64 |
| 96 x 128 x 16, 8 rows | 0.346 | 1.112 | 1.262 | 3.76 |

So `split` and `half` take 64 x 64 x 32 up to 256 tokens and 64 x 128 x 32 above, 8 rows of tiles together. Reading the same 64 columns at every
step (no memory traffic) saves less than a tenth: what is left is work inside the threadgroup.

- **`half(x)` as the high half**: rejected, NVIDIA's Vulkan compiler takes `float(half(x))` for `x`, the low half became 0 and the sums were `half`'s. The
  mask is exact on every driver.
- **Splitting the weights too**, for bf16's range: rejected, a third product at least for models whose bf16 weights rarely fall below 2^-14; they are rounded to half.
- **`split` on Metal**: no tensor cores there, and f32 tiles are as fast as `half`'s.
- **`split` by default**: a sum loses f32's last digits, and the range ends at 65504.

## Amendment, 2026-12-23: 64 x 64 tiles on Metal (kksimp/ail#3001)

On Metal a product of more than 64 tokens takes tiles of 64 tokens by 64 rows, with the loops of a step unrolled
(`DN_UNSTEP`). Measured by ail-llm on an M2 (a 17-layer network of width 768, 3,444 tokens, f16 weights; whole pass):
32 x 64 as it was 704 ms, 32 x 64 unrolled 683 ms, 64 x 64 unrolled 602 to 658 ms, with the same output. Without the
unrolling 64 x 64 is 3.4 times slower: its four accumulators along the tokens are indexed by a variable.

- **64 x 64 from 33 tokens**: rejected after the M2 run of 2026-12-23 (a layer of width 1,280, old tile to new, ms): 64
  tokens f16 1.98 to 2.32 and bf16 2.20 to 2.40, slower by 9 to 17%; 512 tokens 12.03 to 11.37; 1,500 tokens f16 34.02 to
  32.63 and bf16 41.95 to 39.14, faster by 2 to 7%. So 32 x 64 stays up to 64 tokens.
- **64 x 64 for every product over 64 tokens**: rejected, it makes up to 32 tokens more than 32 x 64 does. `Product.pick` keeps
  32 x 64 where those are over a sixteenth of `ntok`. The sixteenth is a guess from the table above, not measured.
- **64 x 128 with 8 SIMD groups** (585 ms): left out, the packed product of std.gpu.71 is faster than both.
- **The unrolling for `std.gpu.conv`'s 2-D product too**: left off (`DN_UNSTEP` 0 there), nobody measured it.
- `AIL_GPU_TILE=32x64` on Metal takes the old tile, to compare. `half`, `gelu` and `bf16` kinds were not measured.
