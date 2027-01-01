# 1476. Small GPU prefill batches (std.gpu.55)

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-03
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer filed the targets (issue 2144: a checked batch of 2 to 8 tokens in 12 to 16 ms)
- **Topic:** 13 — GPU
- **Spec rules:** [std.gpu.55](../spec/std-gpu.md)
- **Relates to:** [ADR 1468](1468-gpu-float-batched-product.md), [ADR 1456](1456-gpu-token-overhead.md)
- **Amended by:** [ADR 1938](1938-gguf-on-metal-side-by-side.md)

## Context

ail-llm checks draft tokens with a `Prefiller` batch. With [ADR 1468](1468-gpu-float-batched-product.md) a batch of 2 to 8
tokens cost about 33 ms against 10.4 ms for one decode step, and batches of 9 to 31 tokens paid for a full tile of 32
(issue 2144). A tile of 8 reads every weight once but spends most of its time on barriers and threadgroup memory for very
few tokens.

## Decision

- `quant.gemv_t_pipeline(dev, ntok, rps)` and `gemv_t_job`: the product for exactly `ntok` tokens (1 to 8) in the decode
  step's float shape, `rps` rows a SIMD group, each weight read and unpacked once for the batch, no threadgroup memory. A
  `Prefiller` uses it for batches of 1 or 2 tokens (`AIL_GPU_GEMV_T` N up to N, 0 never; `AIL_GPU_GEMVT_RPS`).
- A tile of 16 tokens for batches of 9 to 16 (`AIL_GPU_GEMM_TILE` 8, 16, 32 or 64).
- `quant.gemm_f_pipeline_shape` and `gemm_f_job_shape`: tiles of 32 rows by 128 columns a step, four times the columns between
  two barriers, for tiles of 8 or 16 tokens (more needs over 32 KB of threadgroup memory). A `Prefiller` takes it for a tile of
  8 where the columns are a multiple of 128 (`AIL_GPU_GEMM_SMALL=0` turns it off).
- `halfx` (`AIL_GPU_GEMM_HALFX=1`) keeps the activations' tile in half precision too; off by default, as it did not win.
- A batch of up to 8 tokens takes the decode step's larger command buffers, the last waited by spinning
  (`AIL_GPU_PREFILL_SMALL_ENC=0` turns it off).

## Measured (M2, 1.5B MLX 4-bit, `layer.ail decoder-bench`, half activations)

| Batch | Before (ADR 1468) | After |
|---|---|---|
| 1 | not measured | 14.7 ms |
| 2 | about 33 ms | 25.1 to 25.6 ms |
| 4 | about 33 ms | 33.2 ms |
| 8 | 34.5 ms | 34.3 ms |
| 12, 16 | about 79 ms | 50.7, 51.6 ms |
| 32 | 82.2 ms | 82.3 ms |
| 64 | 140.4 ms | 140.3 ms (456 tok/s) |

One step is 10.5 ms. The 32 x 128 tile against 64 x 32: 33.2 against 33.9 ms at 4 tokens, 34.3 against 35.5 at 8. A batch
of 32 chooses the tokens of 32 steps.

## Rejected alternatives

- **`gemv_t` up to 8 tokens**: 45.8 ms at 4 and 99.3 at 8, against 33 and 35 with the tile; with every token's activations
  read by every SIMD group, the activations' traffic outgrows the weights' from 3 tokens.
- **Half-precision activation tiles (`halfx`) by default**: no gain measured.

## Follow-ups

The target of 12 to 16 ms for 2 to 8 tokens is not met: at 4 tokens gate and up take 21.9 ms of the cost measured job by job,
down 16.4. A product that reads the weights once and keeps the tokens' activations in registers for 3 to 8 tokens is next.
