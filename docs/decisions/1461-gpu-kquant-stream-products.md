# 1461. The Q4_K and Q6_K GPU products in the stream form (std.gpu.53)

- **Status:** Accepted (experimental in 0.3); amended 2026-12-03, 2026-12-07 and 2027-01-01
- **Date:** 2026-12-02
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer set the target of beating llama.cpp's GPU decode at the same quant (13.4 ms a token, Q4_K_M, M2)
- **Topic:** 13 — GPU
- **Spec rules:** [std.gpu.53](../spec/std-gpu.md)
- **Relates to:** [ADR 1455](1455-gpu-kquant-float-products.md), [ADR 1459](1459-gpu-stream-products.md)

## Context

ADR 1459 gave the MLX 4-bit products short runs of loads a thread and 11 to 55% more read speed. The K-quant products of
std.gpu.53 kept their shapes: on a row of 1,536 columns the Q4_K lane (a 32-byte chunk) leaves 8 of 32 lanes idle, and on the
down product (8,960 columns, 35 blocks) a lane runs 5 iterations.

## Decision

With half activations `KQuant.q4_k` and `q6_k` use the stream form (`GEMVKS` in `tools/gpu/msl/gemvk.h`: the lanes take every
`32 * KS`-th part, `KS` SIMD groups of a threadgroup split the same rows and add their sums in threadgroup memory). The shape of
each case is the best of `tools/gpu/kbench/kstream.ail` on the M2, cold, as a chain of dependent dispatches:

| product | shape | before | stream form |
|---|---|---|---|
| Q6_K head, 151,936 x 1,536 | 8 rows a SIMD group, 4 SIMD groups | 77.2 GB/s | 83.0 GB/s |
| Q4_K gate and up, 17,920 x 1,536 | 32-byte parts, 8 rows, 2 SIMD groups | 68.4 | 74.6 |
| Q4_K down, 1,536 x 8,960 | 16-byte parts, 1 row over 2 of 4 SIMD groups | 67.9 | 75.9 |
| Q6_K down | 1 row, 2 SIMD groups | 75.4 | 79.8 |
| Q4_K q, k, v, 2,048 x 1,536 | 32-byte parts, 1 row, 4 SIMD groups | 44.4 | 54.3 |

Matrices of over 65,536 Q4_K rows keep the 8-row kernel, Q6_K matrices of up to 2,048 columns and fewer rows the 4-row one, and
the one-job Q4_K over Q6_K q, k, v (std.gpu.53) is unchanged. Every shape of the sweep agreed with the old kernels within 1e-3 of
the largest output; `tests/cases/std_gpu_kquant.ail` checks each new case against the CPU's dequantised sums (relative 1e-5).

## Amendment (2026-12-03): the 7B shapes

ail-llm's 7B Q4_K_M decode ran at 18.8 tokens a second against llama.cpp's 19.8. At its shapes (3,584 columns) every Q4_K
matrix took the split form, chosen at the 1.5B's 1,536 columns. `tools/gpu/kbench/kstream.ail 7b` (M2, the token kernels
against each other): gate and up (37,888 x 3,584) 1,016 us split against 881 with eight rows a SIMD group (`gemv_q4kq32_r8`,
two SIMD groups a threadgroup); o 109 against 103 and q, k 121 against 114 with four rows (`gemv_q4kq32_r4`); the down product
(18,944 columns) stays split, 471 to 477 us against 495 at best otherwise. So only rows over 4,096 columns are split, a Q4_K
matrix of more rows than twice its columns takes eight rows a SIMD group and the others over 2,048 columns four; the 1.5B
shapes keep their kernels. About 4 ms of a 53 ms token over 28 layers. The Q6_K picks stay: within 2% of the best at every
7B shape.

## Amendment 2026-12-07 (NVIDIA shapes, kksimp/ail#2166)

The shapes above are the M2's. `tools/gpu/kbench/kstream.ail` on an RTX 3070 (Windows, under CUDA and Vulkan, same
kernels through std.gpu.61) found them far from the card's best at the 1.5B shapes, in us (CUDA / Vulkan, the token's
shape against the pick):

| matrix | today | pick | shape |
|---|---|---|---|
| down, Q4_K 1,536 x 8,960 | 159 / 128 | 64 / 62 | 8 bytes of qs a part, 8 rows over 4 SIMD groups split 4 ways |
| gate and up, Q4_K 17,920 x 1,536 | 88 / 111 | 64 / 80 | 8 bytes, 8 rows a SIMD group, 2 SIMD groups |
| q, k and o, Q4_K 2,048 x 1,536 | 91 / 100 | 28 / 39 | 8 bytes, 2 rows a SIMD group, 2 SIMD groups |
| down, Q6_K 1,536 x 8,960 | 134 / 91 | 80 / 82 | 4 rows a SIMD group, 4 SIMD groups |
| head, Q6_K 151,936 x 1,536 | 733 / 581 | 663 / 581 | 8 rows over 4 SIMD groups split 2 ways |

Each pick is within 10% of the best of either host, so one set serves both. `KQuant` compiles the five on Vulkan and
CUDA only (`Device.spirv()`), and uses them for half activations at those shapes: Q4_K over 4,096 columns or at most
2,048, and Q6_K over 2,048 columns or 65,536 rows. Metal and the 7B's 2,304 to 4,096 columns keep the shapes above (not
measured on the 3070). On the 3070 8-byte parts win, unlike the M2 (see the rejected 8-byte parts below): with 32-wide
warps and more threads in flight, every lane busy matters more than re-reading the 16-byte header.

## Amendment 2027-01-01 (the other GGUF formats)

Only Q4_K and Q6_K with half activations had the stream form. Every other GGUF format, and those two with f32 activations, gave a
row to one thread, and a 1.5B Q8_0 model wrote on the M2 at half of llama.cpp's speed. On Metal one vector's product in any integer
GGUF format now takes SIMD groups (`tools/gpu/msl/gemvb.h`), in shapes timed by `tools/gpu/kbench/blanes.ail` (M2, f32
activations, GB/s, one thread a row against the pick):

| matrix | one thread | pick | shape |
|---|---|---|---|
| Q8_0 1,536 x 1,536 | 25 | 79 | a row over 4 SIMD groups, 4 a threadgroup |
| Q8_0 1,536 x 8,960 | 24 | 85 | the same |
| Q8_0 8,192 x 2,048 | 48 | 85 | a row a SIMD group |
| Q8_0 17,920 x 1,536 | 73 | 86 | the same |
| Q8_0 151,936 x 1,536 | 76 | 89 | a row over 4 SIMD groups |
| Q4_0 1,536 x 8,960 | 20 | 78 | 2 rows over 4 SIMD groups |
| Q4_0 17,920 x 1,536 | 62 | 71 | 4 rows a SIMD group |
| MXFP4 2,880 x 2,880 | 25 | 58 | 2 rows a SIMD group |

With these kernels, in shapes from before that timing, ail-llm's 1.5B Q8_0 model wrote 54.1 and 51.5 tokens a second after 75 and
800 tokens, 27.5 and 26.7 before them (llama.cpp 52.1 and 51.4), with the same text. Q4_1, Q5_0, Q5_1, Q2_K, Q3_K and Q5_K take
Q4_0's shapes and were not timed. Vulkan and
CUDA are unchanged. The sums keep std.gpu.53's bound, not their bits. `tools/gpu/test_gemvb.sh` runs the lanes of every format as
C++ against double precision; `tests/cases/std_gpu_blocks.ail` and `std_gpu_kquant.ail` run the kernels.

## Rejected alternatives

- **Splitting the head's rows over SIMD groups** (4 a row): 58.6 GB/s against 83.0; the head has rows enough to fill the GPU.
- **8-byte Q4_K parts everywhere** (every lane busy on 1,536 columns): 53.9 GB/s on q, k, v (best 54.3), 70.6 on gate and up
  (74.6), 66.9 on down (75.9); each part re-reads its block's 16-byte header.
