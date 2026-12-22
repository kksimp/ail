# 1688. A window for the flash attention, and Q8_0 weights in the MLX-shaped product

- Status: Accepted
- Date: 2026-12-22
- Decided by: AI (delegated, ADR 0076)

## Context

Ail-LLM's music diffusion transformer takes 926 ms a step on an M2 GPU against 521 ms for acestep.cpp. Its Q8_0 products
(`gemm_k_pipeline`) are about 664 ms of it (kksimp/ail#2901), and its attention 218 ms: half the layers use a symmetric window
of 128 positions, which `attn_flash_mx` lacked, so they ran on `dit.attn` (kksimp/ail#2902).

## Decision

std.gpu.55 is amended:

- `FlashMx.win` compiles a window into `attn_flash_mx`: one more constant, `win`, the positions each way of a query's index.
- `GemmX.fmt` 8 runs the MLX-shaped product on Q8_0 blocks, with `gemm_x_job_q8`.

Both are options a caller asks for, so existing jobs and defaults are unchanged. No speed is claimed until
`tools/gpu/layer/ditbench.ail` has run on a Mac.

## Rejected alternatives

- A window constant on every `attn_flash_mx` job: callers that build their own `gpu.Job` would bind one constant too few.
- Unpacking Q8_0 to a second half-precision copy on the device: 117 MB more a layer set for every 58.7M weights, and the file's
  blocks could no longer be mapped in place.
