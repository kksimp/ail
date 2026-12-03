# 1468. The float batched product of GPU prefill (std.gpu.55)

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-03
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer set the targets (mlx-lm 621 and llama.cpp 701 prompt tokens a second on the M2)
- **Topic:** 13 — GPU
- **Spec rules:** [std.gpu.55](../spec/std-gpu.md)
- **Relates to:** [ADR 1456](1456-gpu-token-overhead.md), [ADR 1462](1462-gpu-attention-short-runs.md), [ADR 1465](1465-gpu-mapped-weights.md)

## Context

In the float modes a `Prefiller` still ran every batched product as the integer product of the exact profile: the activations
packed into digits, the 4-bit weights read once a digit, and a fold over every group. ail-llm measured about 114 prompt tokens a
second on the 1.5B model (issue 2130), five to six times behind mlx-lm and llama.cpp. The attention of a batch was the exact
profile's four jobs, 48 ms of a batch of 64.

## Decision

- `quant.gemm_f_pipeline(dev, bt, halfw)` and `quant.gemm_f_job` (`tools/gpu/msl/gemmf.h`): a threadgroup of 128 threads
  dequantises a tile of 64 rows, 32 columns a step, into threadgroup memory, and multiplies it by a tile of `bt` tokens (8, 32 or
  64) of f32 activations with 8 x 8 SIMD-group matrices, f32 accumulators. With `halfw` the dequantised weights are rounded to
  half precision, the precision of MLX's own products, which halves their threadgroup memory.
- A `Prefiller` in the float modes runs its products this way: a tile of 8 tokens up to 8, else 32; half-precision weights with
  half-precision activations (`planes` -1), f32 with f32 activations. The batched head runs in slices of rows into the logits'
  buffer, then the argmax of each token.
- With half-precision activations its attention is `attn_two_tok`, one job: a threadgroup of 512 for each token and head, the body
  of the decode step's `attn_two_h` (ADR 1462), made generic in its output type.
- `AIL_GPU_GEMM_TILE` (8, 32, 64) and `AIL_GPU_GEMM_HALF` (0, 1) override the choices, for measuring.

## Measured (M2, 1.5B shape, `layer.ail decoder-bench 64 28 -1`, position 64)

| | batch 8 | batch 32 | batch 64 |
|---|---|---|---|
| Integer product (main before) | | | about 114 tok/s (ail-llm) |
| Tile 32, f32 weights | 38.8 ms | 83.0 ms | 153.4 ms (417 tok/s) |
| Tile 32, half weights (default) | 34.5 ms | 82.2 ms | 140.4 ms (456 tok/s) |
| Tile 64, f32 weights | | | 575 ms (111 tok/s) |
| Tile 64, half weights | | | 139.6 ms (459 tok/s) |

The batch of 32 chooses the tokens of 32 steps in every row. At 64 tokens with half weights the costs alone are: gate and up
69.4 ms, down 41.7, head about 26, qkv about 17, o about 15, attention 13.3 (48 with the four jobs).

## Rejected alternatives

- **Tile 64 with f32 weights**: 3.7 times slower than tile 32, most likely because its 20 KB of threadgroup memory leave one
  threadgroup a core. With half
  weights it ties tile 32, so 32 stays the default.
- **Half-precision activations in the tiles too**: not measured yet. With a tile of 32 tokens the activations' tile is half the
  size of the weights' f32 tile, so halving the weights saves more memory; a follow-up can try both.
- **The integer product with more tokens a pass**: it still reads each weight once a digit and folds every group; the float
  product reads it once a tile.

## Follow-ups

The gap to 621 is the products' arithmetic rate (gate and up, down) and small batches (4 tokens in 33 ms, against a target of
25 ms for drafts); K-quant matrices in the `Prefiller` (issue 2130, part 3).
