# 1912. Experts and every GGUF format's one-vector product by SIMD groups on Metal

- Status: Accepted
- Date: 2027-01-01
- Decided by: AI (delegated, ADR 0076)

## Context

A decode step of an MLX, Q4_K or Q6_K matrix ran on the M2 in kernels with SIMD groups (ADR 1455, ADR 1461). Every other GGUF
format, every mixture of experts (ADR 1677) and the attention of every model with options ran one thread a number. On an 8 GB M2
(tokens a second, GPU, CPU, llama.cpp's GPU): a 1.4B Q8_0 model wrote 25, 32 and 58; a 1B mixture of 32 experts in Q4_K_M wrote 41, 92
and 163, and read its prompt at 192, 188 and 2,347. Of the 2.9 s that prompt took, 2.24 s were the experts: each token read its
own experts' weights, though a batch of 512 tokens uses each expert about 128 times.

## Decision

std.gpu.53 is amended: on Metal one vector's product of a matrix in any integer GGUF format takes the stream lanes that Q4_K and Q6_K have,
with a row's shape per format (`lane_shape`, timed by `tools/gpu/kbench/blanes.ail`).

std.gpu.62 is amended, on Metal:

- A step's experts run in those lanes.
- A batch's tokens are grouped by expert: picks sorted by a count, cut into tiles of 16, 32 or 64 tokens, and multiplied by `gemm_mx`
  (`MX_MOE`), which reads each weight once for a tile. The gate, the up product and the activation are one kernel. The tile follows the
  mean picks of an expert, from the model's shape and the batch alone, so the same prompt takes the same path each time.
- The residual, scaled or not (std.gpu.63), is added in the product or the experts' sum before it: two dispatches a layer fewer.
- A model whose options leave plain scores, or only scale them, takes the plain model's attention.

The picks and their weights keep their bits. The sums keep std.gpu.53's bound, not their bits. Vulkan and CUDA are unchanged.

`tools/gpu/test_experts.sh` runs the grouping, the tiles and the lanes of all 14 formats as C++ against double precision, and the tests
of std.gpu.53 and std.gpu.62 pass through SPIR-V with the new kernels forced on (`AIL_GPU_KQ_LANES=any`).

## Rejected alternatives

- Counting threadgroups with an indirect dispatch: a tile without picks already ends at its first read, and an indirect dispatch needs
  new device calls and a barrier between the count and the product.
- Running each expert as its own job from the CPU: the router's picks would have to come back to the host once a layer.
- Repacking the experts at load: a second copy of most of the model.
- `simdgroup_matrix` tiles for few picks an expert: a tile of 64 with 3 tokens does 21 times the arithmetic it needs.
