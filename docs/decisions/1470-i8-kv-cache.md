# 1470. An 8-bit key and value cache: Q8_0 blocks, an exact writer and a value mix (type.bytes.57)

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-03
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer approved the 8-bit cache idea on 2026-12-03 (kksimp/ail#2148)
- **Topic:** 04 — Types
- **Spec rules:** [type.bytes.57](../spec/04-types.md), [type.bytes.60](../spec/04-types.md) (amended 2026-12-04), [std.gpu.56](../spec/std-gpu.md)
- **Relates to:** [ADR 1361](1361-decode-step-kernels.md), [ADR 1346](1346-rows-fold-kernels.md), [ADR 1344](1344-block-q-multi-token.md)

## Context

For a Qwen 1.5B shape (28 layers, 2 KV heads of 128) a half-precision cache holds 28.7 KB a position. At 4k positions a token reads 117 MB of it, and at 32k it reads 940 MB, more than the 0.87 GB of Q4_K_M weights. Long-context decode is then bound by the cache read. kksimp/ail#2148 asks for keys and values stored as `i8` with one scale a block, scores as integer dots, a writer that rounds a token's K and V inside the step, and the same cache bytes on every machine, so ail-llm's saved prefix files stay portable.

## Decision

- **The format is Q8_0** (`type.bytes.25`): a half-precision scale and 32 `i8` a block, along the head dimension of one position and KV head. That is 1.0625 bytes a number, 53% of the half-precision cache (15.2 KB a position for the 1.5B). A block belongs to one position, so a position is written once and never changes.
- **The writer `push_q8_0` is exact.** It rounds each number to half precision, then takes `d` as the half nearest `a / 127` and each weight as `round(h / d)`. Both are exact functions of the halves. The double quotients are correctly rounded and can never fall on the wrong side of a midpoint (`a / 127` is at least 2^-19 away from a half's midpoint; `h / d` is either exactly a tie or at least 2^-12 from one), so a GPU writer with correctly rounded single division gives the same bytes. Rounding to half first makes the input of the CPU and GPU writers the same type.
- **Scores are `scores_q8_0` (type.bytes.60, amended 2026-12-04).** The first form reused `rows_q8_0` (`type.bytes.33`) with the GQA query heads as its tokens. On the M2 that path was 17% slower than the half-precision cache at 1k to 16k positions: with more than one token, `rows_q` folds the block sums in a scalar AIL loop (54% of the time). `scores_q8_0` has `scores_f16`'s arguments, rounds the query to `i8` itself, and runs one assembled kernel a head (`rt.vec_scoresq8`: x86-64 AVX2 `vpmaddubsw` of `|k|` by the query with the key's sign, exact for every byte; ARM64 `sdot` where the CPU has it, else its AIL definition), the block sums and their fold in one pass over the keys. The fold is `acc = acc + d * (s * v)`, block order, then `acc * scale`, the same bits on both targets. `pack_i8` is not used for the query: it orders a group's even inputs before its odd ones for the 4-bit products.
- **`mix_q8_0` adds the value rows in double:** `out = out + (w * d) * q` per feature, positions in order, each operation rounded on its own. The assembled kernel `rt.vec_mixq8` (x86-64 AVX2, ARM64 NEON) runs one head and 32 features over all positions in one call. It vectorises across features, so it does the same operations in the same order: the same bits on both targets, and a query's output does not depend on the other queries of a pass. `rt.vec_mixq8x2` (2026-12-04) does two query heads and 16 features at once, each value row widened once for both, with the same operations a feature: on cloud x86-64 the mix of 56 KV heads x 6 query heads at 4,096 positions went from 31.5 to 25.2 ms.

## Exactness, stated plainly

- The cache bytes are identical on x86-64, ARM64 and (with the GPU writer) Metal, given the same halves.
- The score dots are exact integers; the fold is a fixed sequence of correctly rounded operations, so the CPU scores are the same bits on both CPU targets.
- The whole CPU attention (scores, `softmax_rows`, `mix_q8_0`) is the same bits on x86-64 and ARM64, and a token in a pass equals the token alone.
- CPU and GPU attention outputs will not be bit-identical. Metal's `exp` is not correctly rounded and the GPU folds in single precision. The issue's portability need is met by the cache bytes, which are.

## Measured

Cloud x86-64 and qemu ARM64, `tests/native/run/kvq_q8.ail`: 96 `mix_q8_0` cases bit for bit equal to the loop a caller writes (head sizes 32 to 128, 1 to 6 heads, 1 to 33 positions, offsets, strides, pooled extremes), the writer equal to the definition written out, and a 128-wide head over 1 to 100 positions within 0.008 of the same head in doubles (values in -2..2). `tests/native/run/kvq_scores.ail`: 96 `scores_q8_0` cases (head sizes 32 to 256, 1 to 6 heads, 1 to 37 keys, raw key bytes from -128 to 127) bit for bit equal to the loop a caller writes, and equal to `rows_q8_0` for one head, on x86-64 and qemu ARM64. Cloud x86-64, 56 KV heads of 6 query heads over 4,096 positions: `scores_f16` 19.0 ms, `scores_q8_0` 11.3 ms.

## Consequences

- ail-llm opts in with its own quality check against the half-precision cache (kksimp/Ail-LLM#98); the half-precision path is unchanged.
- The GPU part is `std.gpu.kv8` (std.gpu.56), a module of its own so the decoder's files are untouched; the decoder or ail-llm wires it in.

## The GPU part (std.gpu.56)

- **The writer** `kv8_write` is the same rule in Metal: `half(precise::divide(a, 127.0f))` and `round(precise::divide(h, d))`. A correctly rounded single quotient is far enough from every midpoint and tie (the bounds above), so the bytes equal `push_q8_0`'s. Before any Mac run, the kernel's code compiled as C++ gave the same bytes as `push_q8_0` on 200,000 blocks (random numbers at 40 scales, ties, random finite halves).
- **The attention** has two dispatches, in the shape of the decoder's `attn_two_h`. First, a threadgroup of 256 for each query head and chunk of 256 positions: the query in `i8`; a SIMD group a position, each lane the exact integer dot of four key bytes times `d * sq`, added by `simd_sum`; the chunk's maximum and exponentials; then four value features a thread. Then a threadgroup a head merges the chunks with the usual rescaling by `exp(m_c - m)`. The decoder's one-job kernels keep the scores of a head in threadgroup memory and so stop at 2,048 positions; the 8-bit cache matters most beyond that, so it has no such limit. `hd` is 64 or 128 (a SIMD group covers a row).
- **Measured on the M2** (one token through 28 layers of 12 heads over 2 KV heads of 128, one `run_all`; `tests/cases/std_gpu_kv8.ail` green first): 2.19 ms at 1,024 positions, 2.91 at 2,048, 5.20 at 4,096, 18.9 at 16,384 and 37.5 at 32,768; the half-precision `attn_two_h` takes 1.71 and 3.06 ms at 1,024 and 2,048 and stops there.
- **Rejected for the GPU:** one threadgroup a KV head so a key row is read once for all its query heads. On the M2 it ran 5.5 ms at 1,024 positions: too few threadgroups to fill the GPU, and 26 KB of threadgroup memory each. One position a thread with whole block sums (the first version) read rows with no coalescing and ran 2.3 to 52.7 ms.
- **Rejected:** wiring it into `Decoder.step` here. `std/gpu/token.ail` belongs to the GPU lane; a module of jobs lets the decoder (or ail-llm) choose how to use it.

## Amendment 2027-01-01 (Vulkan and CUDA, issue 2586)

The kernels were Metal only. std.gpu.61 translates them unchanged for Vulkan and CUDA, so `kv8.pipelines` no longer
refuses a SPIR-V device. The attention needs `msl_simd()` (subgroups of 32 or 64 lanes). On lavapipe with
`AIL_GPU_VK_SPLIT=1`, `tests/cases/std_gpu_kv8.ail` passes; all four kernels also translate to PTX, not yet run on a CUDA
card. Making it work found two wrong results in the translator (std.gpu.61), repaired on their own: `round` of a half
followed the driver, and a `float` made a `half` and back could keep its full precision. The query is rounded to `i8` with
`precise::divide`, since an exact half (-100.5) must divide exactly before `round` sees it. The Metal kernel changes in
that one line and needs a Mac run. `Decoder` and `Prefiller` still keep half-precision caches.

- Rejected: hand-written SPIR-V kernels for the cache. A second copy to keep in step, for what the translator already does.

## Rejected alternatives

- **KIVI's per-channel key scales.** A channel's scale spans positions, so a block stays open until it fills, and the newest positions need a separate half-precision window. Q8_0 blocks are immutable and reuse the exact integer kernels that exist. ail-llm's quality check decides whether per-channel keys are worth that later.
- **Values by feature (the half-precision cache's layout) with integer weights.** The block scale would span positions, with the same open-block problem, and the softmax weights rounded to `i8` lose small weights next to a large one.
- **An integer mix.** The weights come from `exp`, which differs between CPU and GPU anyway, so an integer mix buys no cross-device exactness and costs precision.
- **Single-precision accumulation on the CPU.** It would not match across x86-64 and ARM64 unless every operation were the same; double costs nothing at this size and keeps the bits.
