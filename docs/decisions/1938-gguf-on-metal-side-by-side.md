# 1938. Float models on Metal: matrix attention in the step, wider prompt tiles, and independent jobs side by side

- Status: Accepted
- Date: 2027-01-01
- Decided by: AI (delegated, ADR 0076)
- Amends: [ADR 1476](1476-gpu-small-prefill-batches.md), [ADR 1491](1491-gpu-attention-split.md),
  [ADR 1552](1552-gpu-prefill-attention-split.md), [ADR 1678](1678-gpu-flash-decoding-attention.md),
  [ADR 1773](1773-gguf-formats-mlx-shaped-prefill.md)

## Context

On an M2 a 1.5B Q4_K_M wrote 9% slower than llama.cpp after 2,000 tokens, and read prompts at 81% of its speed (75 tokens) to 91%
(800). The step's attention read each value once for every query head. A pass waited after every job, though the formats of q, k and v,
and the tiles of 64 tokens and of the rest, don't read each other. Its last layer ran for tokens whose output nobody reads. Its
products were already as fast as llama.cpp's kernel when timed alone.

## Decision

- **The step's attention** (std.gpu.50): from position 1,024 `attn_decm`. A SIMD group takes a run of positions for all the query heads
  of a KV head and multiplies 8 x 8 blocks, so each key and value is read once. Models with options whose attention is the plain one
  (std.gpu.62) take it too.
- **Prompt tiles** (std.gpu.55): MLX, Q4_K and Q6_K weights by 128 tokens or more in `64 128 64 hmma nopf t256`, 256 threads a tile.
- **Jobs side by side** (std.gpu.51): `gpu.Job.beside` marks a job that needs no barrier before it, and `gpu.ENC_CONCURRENT` is no longer
  for measuring only. In a pass only the jobs of one product are marked. Every other job keeps its barrier, so attention never reads a
  cache the same pass is still writing, and two batches never overlap.
- **Parallel blocks and biases** (std.gpu.64): in a step of these models the feed-forward's product runs beside q, k and v, and its
  activation beside the RoPE and cache write. A bias of the o or down product is added to the residual beside a norm, not in a job of
  its own.
- **The last layer's end** (std.gpu.51): a pass that chooses after its last token alone runs it, after the attention, for the last
  32 tokens.

The sums of the attention and of the tiles come in another order, within the float mode's error. The other parts change no number.

On the M2 with 8 GB, a 1.5B Q4_K_M, alone on the machine, tokens a second (llama.cpp b12359, Metal, in the same session):

| writing after | before | now | llama.cpp |
|---|---|---|---|
| 1,098 tokens | 67.7 | 70.9 | 72.9 |
| 1,997 | 64.9 | 69.3 | 70.8 |
| 3,999 | 58.8 | 66.1 | 66.4 |

| prompt of | side by side and short end off | now | llama.cpp |
|---|---|---|---|
| 33 tokens | 317 | 330 | 425 |
| 75 | 521 | 620 | 644 |
| 300 | 765 | 790 | 838 |
| 800 | 800 | 816 | 881 |
| 2,350 | 795 | 795 | 820 |

The wide tile alone read 300 to 2,350 tokens of Q4_K_M 4% faster (75 tokens, one whole tile, 5% slower), and a 1.5B in MLX 4-bit 800
tokens at 880 against 827 and 2,350 at 852 against 798 (75: 664 against 682). The same next tokens in every row.

`tools/gpu/test_attndec.sh` and `tools/gpu/test_gemmx.sh` run the kernels as C++ against double precision.

## Rejected alternatives

- Two blocks a step in `attn_decm`: no gain in two tables of 13 shapes at 300 to 4,000 positions. Other counts of parts and blocks are
  within the noise, or faster at 1,100 and slower at 4,000.
- `attn_decm` below position 1,024: level (77.3 and 77.6 tokens a second at 75, 73.3 and 73.1 at 800), so the short forms stay.
- Other math modes of the Metal compiler, and tiles of 128 tokens: slower or level.
- llama.cpp's own tile: 22.3 ms a layer at 512 tokens against 21.7.
- No barriers at all in a plain model's step: that bounds the gain at about 0.8 ms a token (ADR 1456) and its jobs do read each other.
- Smaller command buffers, so the device starts sooner: within the noise.
