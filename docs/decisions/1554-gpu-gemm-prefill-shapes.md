# 1554. Shapes of the float batched product for prefill: half tiles, deeper steps, more threadgroups (std.gpu.55)

- **Status:** Accepted (experimental; untested on the M2 when written)
- **Date:** 2026-12-07
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 13 — GPU
- **Spec rules:** [std.gpu.55](../spec/std-gpu.md)
- **Relates to:** [ADR 1468](1468-gpu-float-batched-product.md), [ADR 1476](1476-gpu-small-prefill-batches.md)

## Context

On the M2 with half-precision activations (`planes` -1, the 1.5B shape: dim 1536, ffn 8960, 28 layers) prefill ran at about
480 to 500 prompt tokens a second from 64 to 1024 tokens, against 690 to 708 for mlx-lm. At 1024 tokens the products were 61%
of the time: gate and up 1148 ms, down 710, qkv 297, o 250. Per multiply-add, qkv and o ran about 2.5 times slower than gate
and up, and down 1.25 times: with tiles of 64 rows by 32 tokens a batch of 64 gives qkv 64 threadgroups and o and down 48,
too few to fill 10 cores. Every tile also kept the activations in f32, two barriers per 32 columns, and a threadgroup tile of
all `bt * 64` results for the way out.

## Decision

- `tools/gpu/msl/gemmf.h` takes tiles of 32, 64 or 128 rows and steps of 32, 64 or 128 columns (`br * bk` 1024, 2048 or
  4096, so a thread loads 4, 8 or 16 bytes of weights a step in one vector load, all of one group), at most 16 accumulators a
  SIMD group, the tiles within 32 KiB. The weights are dequantised as 4-vectors (`fma` of each element as before, so the same
  numbers) and stored as 4-vectors.
- `MF_SGOUT` (default 1): after the last step each SIMD group writes its own 8 x 8 blocks through 64 floats of threadgroup
  memory, so the threadgroup memory is only the tiles of a step (a tile of 64 tokens by 64 rows no longer needs 16 KiB).
- `quant.gemm_f_pipeline_out(dev, bt, br, bk, halfw, halfx, sgout)` makes any such shape; `gemm_f_pipeline_shape` is it with
  `sgout`.
- A `Prefiller` with half-precision activations now keeps the activations' tile in half precision too (`halfx`): those are the
  activations the decode step multiplies in this mode, and it halves their threadgroup memory and loads. With 32 or more tokens
  a tile it takes 32 x 64 (rows x columns a step) where tiles of 64 rows would make fewer than 256 threadgroups (qkv, o, down),
  128 x 32 from 512 (gate and up, the head: 16 accumulators a SIMD group, each loaded block used more often), else 64 x 64.
  The f32 mode and tiles of 8 or 16 keep 64 x 32.
- Knobs for measuring in one build: `AIL_GPU_GEMM_ROWS` (32, 64, 128), `AIL_GPU_GEMM_BK` (32, 64, 128),
  `AIL_GPU_GEMM_SGOUT` 0, `AIL_GPU_GEMM_HALFX` 0 or 1. ROWS 64, BK 32, SGOUT 0, HALFX 0 is the product before this ADR.

## Numbers

The sums are still in the GPU's order with f32 accumulators; only the rounding of the activations to half precision is new
in this mode. std.gpu.55 now states the bound with `halfx` (`2e-3` of the sum of the terms' magnitudes, the bound
`tests/cases/std_gpu_gemmf.ail` already checked). The chosen tokens stay those of `Decoder.step` within the float mode's error.

## Rejected alternatives

- **Split-K for the small matrices** (two threadgroups a tile, summed after): more threadgroups without smaller tiles, but a
  second job or atomics and another order of the sums; smaller row tiles come first.
- **Tile 64 tokens by default**: reads the weights once for a batch of 64, but halves the threadgroups of qkv, o and down,
  which are already too few. `AIL_GPU_GEMM_TILE=64` measures it with the new shapes.
- **Activations in half in device memory**: would halve the activations' reads from memory too, but changes the buffers the
  other prefill kernels write; a follow-up.

## Measured

Not yet: the Mac measures `AIL_GPU_PREFILL_TIMING=1` with the defaults against `AIL_GPU_GEMM_ROWS=64 AIL_GPU_GEMM_BK=32
AIL_GPU_GEMM_SGOUT=0 AIL_GPU_GEMM_HALFX=0` (the old product) and the single knobs, and the defaults change with the result.
