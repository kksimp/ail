# 1912. Experts by SIMD groups on Metal

- Status: Accepted
- Date: 2027-01-01
- Decided by: AI (delegated, ADR 0076)

## Context

A decode step's products ran on the M2 in kernels with SIMD groups (ADR 1461), but every mixture of experts (ADR 1677) and the
attention of every model with options ran one thread a number. On an 8 GB M2 (tokens a second, GPU, CPU, llama.cpp's GPU) a 1B
mixture of 32 experts in Q4_K_M wrote 41, 92 and 163, and read its prompt at 192, 188 and 2,347. Of the 2.9 s that prompt took, 2.24 s were the experts: each token read its
own experts' weights, though a batch of 512 tokens uses each expert about 128 times.

## Decision

std.gpu.62 is amended, on Metal:

- A step's experts run in the lanes of std.gpu.53. The parts of all the rows a SIMD group makes (gate and up, or the down rows of
  every pick) are one list that the 32 lanes share, as a row of 512 or 1,024 weights is only 8 or 16 parts.
- A step's RoPE, cache write and attention are one job, as are a scaled add and the norm after it. One job sorts a batch's picks. A
  step of a model with options can be encoded ahead (`STEP_AHEAD`).
- A batch's tokens are grouped by expert: picks sorted by a count, cut into tiles of 64 and of 16 tokens, and multiplied by `gemm_mx`
  (`MX_MOE`), which reads each weight once for a tile. The gate, the up product and the activation are one kernel. The tiles follow the
  mean picks of an expert, from the model's shape and the batch alone, so the same prompt takes the same path each time.
- The residual, scaled or not (std.gpu.63), is added in the product or the experts' sum before it: two dispatches a layer fewer.
- A model whose options leave plain scores, or only scale them, takes the plain model's attention.

The picks and their weights keep their bits. The sums keep std.gpu.53's bound, not their bits. Vulkan and CUDA are unchanged.

`tools/gpu/test_experts.sh` runs the grouping, the tiles and the lanes of all 14 formats as C++ against double precision, and the tests
of std.gpu.62 to std.gpu.64 pass through SPIR-V with the new kernels forced on (`AIL_GPU_KQ_LANES=any`).

On the M2, 32 experts of 512 x 1024 in Q4_K, 8 a token, one layer in a run of 24 (ms):

| tokens | before | tiles of 16 | 64 | 64 and 16 |
|---|---|---|---|---|
| 1 | 0.56 | 0.137 (no tiles) | | |
| 64 | | 1.44 | 2.98 | 1.44 |
| 128 | | 2.40 | 3.06 | 2.42 |
| 192 | | 3.41 | 3.14 | 3.10 |
| 256 | | 4.41 | 4.62 | 3.73 |
| 384 | | 6.34 | 6.16 | 5.66 |
| 506 | 83 | 8.19 | 7.53 | 6.78 |

A tile of 64 costs less for each token it holds, a tile of 16 less for each place left empty, and an expert leaves half a tile empty
on average: so both, the large ones first.

## Rejected alternatives

- A tile that multiplies only its rows with tokens: 11.4 ms at 506 tokens against 7.5, as the loop is no longer unrolled in full.
- Tiles of 32: slower than 16 up to 256 tokens and than 64 at 506.
- A lane loop for each matrix, the next one starting at the lane after the last one's parts: 0.224 ms a token against 0.137, as the
  loops still run one after the other, each with half or three quarters of the lanes idle.
- Counting threadgroups with an indirect dispatch: a tile without picks already ends at its first read, and an indirect dispatch needs
  new device calls and a barrier between the count and the product.
- One job for a step's norm, f32 router and picks: no gain on the M2, and a second copy of the router's product.
- Running each expert as its own job from the CPU: the router's picks would have to come back to the host once a layer.
- Repacking the experts at load: a second copy of most of the model.
- `simdgroup_matrix` tiles for few picks an expert: a tile of 64 with 3 tokens does 21 times the arithmetic it needs.
