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

Both are options a caller asks for, so existing jobs and defaults are unchanged.

Measured with `tools/gpu/layer/ditbench.ail` on an M2, made-up weights, one run, 24 layers' time:

| Part | Before | After |
|---|---|---|
| Q8_0 products | 627 ms (`gemm_u4f`, tile 32) | 444 ms (`64 64 32 hmma nopf q8`, the step's loops unrolled) |
| Attention | 12 windowed layers on `dit.attn`, 17.3 ms a layer | 39 ms in all (`16 1 8 kf qt win`, half queries), 44 ms with f32 queries |

The products miss kksimp/ail#2901's 390 ms. For Q8_0 the step's loops are unrolled in full: with them rolled that shape
took 470 ms, and it was 510 ms with loads ahead of the products. A sweep of about 120 shapes after the unrolling found none
faster; many take several times as long, so a caller names the shape. Reading the weights from a half-precision copy, so
nothing is unpacked, gained under 6% with loads ahead, so no repacked layout is built.

With made-up weights, all GPU jobs of the 24 layers in one `run_all` (`tools/gpu/layer/ditstep.ail`) took 475 ms against 873
before. Ail-LLM's real step was 926 ms before; its time after is not yet measured.

Amended 2026-12-23: `GemmX.fmt` 6 does the same for Q6_K blocks. `gemm_k_pipeline` unpacks them byte by byte, twice the
loads and three shifts a weight, for a tile of 32 tokens; here four weights come from two words, for a tile of up to 64. A
4B Q6_K model read a 256-token prompt at about 50 tokens a second on an M2 with `gemm_k_pipeline`. The new form is checked as
C++ (`tools/gpu/test_gemmx.sh`) and not yet timed on a Mac.

## Rejected alternatives

- A window constant on every `attn_flash_mx` job: callers that build their own `gpu.Job` would bind one constant too few.
- Unpacking Q8_0 to a second half-precision copy on the device: 117 MB more a layer set for every 58.7M weights, and the file's
  blocks could no longer be mapped in place.
