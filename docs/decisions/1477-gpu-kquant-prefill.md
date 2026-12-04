# 1477. GGUF K-quant matrices in the GPU Prefiller (std.gpu.55)

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-03
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); ail-llm asked for it in issue 2144
- **Topic:** 13 — GPU
- **Spec rules:** [std.gpu.55](../spec/std-gpu.md)
- **Relates to:** [ADR 1455](1455-gpu-kquant-float-products.md), [ADR 1468](1468-gpu-float-batched-product.md), [ADR 1476](1476-gpu-small-prefill-batches.md)

## Context

`open_prefiller` refused a decoder with K-quant matrices (std.gpu.53), so a Q4_K_M file's GPU prompt ran a decode step a
token: 74 to 78 tok/s for ail-llm on the M2, against llama.cpp's 701 on the same file.

## Decision

- The tiled float product of ADR 1468 takes a format (`MF_FMT`): 4 (Q4_K) or 6 (Q6_K). A step of 32 columns is one sub-block
  of a Q4_K block or one quarter of a Q6_K half; each thread unpacks 16 weights of its row from the file's block (scale and
  minimum, or scale, low and high bits) into the tile, and the rest of the kernel is unchanged.
- The kernel writes row `r` of token `t` to `out[t * ostride + obase + r]` with `bias[obase + r]`, so each part of a stacked
  matrix (q and k in Q4_K, v in Q6_K) is its own job writing its rows.
- `quant.gemm_k_pipeline(dev, fmt, bt, halfw)` and `quant.gemm_k_job(...)`. A `Prefiller` uses them for every K-quant
  matrix, the head in slices of rows as for MLX; the attention and the other jobs are those of the float modes.
- `layer.ail decoder-bench` with `AIL_BENCH_KQ=1` builds the Qwen 1.5B shapes in Q4_K_M's formats (v, down and the head in
  Q6_K), random blocks.

## Measured (M2, `decoder-bench 64 28 -1`, `AIL_BENCH_KQ=1`)

| | step | batch 8 | batch 16 | batch 32 | batch 64 |
|---|---|---|---|---|---|
| K-quant | 15.64 ms | 38.5 ms | 54.8 ms | 85.9 ms | 144.8 ms (442 tok/s) |
| MLX 4-bit, same run | 10.55 ms | 35.0 ms | | | 139.8 ms (458 tok/s) |

A batch of 32 chose the tokens of 32 steps in 31 rows (random weights; the batch and the steps add in different orders). At
64 tokens, alone: gate and up 69.5 ms, down 43.3, qkv 24.4 (two jobs a layer), head 25.0, o 13.3, attention 12.4.
tests/cases/std_gpu_token_kq.ail checks a batch of the K-quant model against the same batch of an MLX model with the same
weights.

## Rejected alternatives

- **Dequantising the K-quant file to MLX's format at load**: a second copy of the weights (4.3 GB on a 7B), against
  ail-llm's mapped, no-copy load (ADR 1465).
- **One decode-step product a token** (the K-quant matrix-vector kernels, `ntok` jobs): reads the weights once a token, the
  cost the batch exists to avoid.
- **A kernel of its own per format**: the tile, the SIMD-group products and the epilogue are the same; only the unpacking of
  16 weights differs.
