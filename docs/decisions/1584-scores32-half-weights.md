# 1584. Single-precision scores for half-precision and bfloat16 rows

- **Status:** Accepted
- **Date:** 2026-12-13
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** Standard library (bytes), model runners
- **Spec rules:** type.bytes.77

## Context

A model runner with half-precision or bfloat16 weights multiplies each weight row by every token of a prompt pass.
ail-llm does this with `scores_f16` and `scores_bf16` (`type.bytes.38`), or `matmul_q`'s half kinds, whose numbers are
exact `float` arithmetic: 16 partial sums, no fused multiply-add, four lanes on x86-64. On a 4-core x86-64 VM a 1.5B
F16 model's 400-token prompt ran at 35.7 tokens a second against 92.4 for llama.cpp (AVX2 build), and the products were
about 70% of the time. `attend_f16` (`type.bytes.65`, [ADR 1564](1564-attend-f16-single-precision.md)) already defines a
single-precision score with 16 fused partial sums and the same bits on every target.

## Decision

`sc.scores32_f16(...)` and `sc.scores32_bf16(...)` (type.bytes.77) take `scores_f16`'s arguments and push its numbers in
its order, each computed in `f32` with 16 fused partial sums halved as `dot32`'s (the dot `attend_f16` used when this
was written; ail 2626 later made `attend_f16`'s dot one in order, which this does not follow) and rounded to `f32`
after the scale. The call
rounds a block of heads to singles and widens a chunk of keys to singles once (in a per-thread scratch mapping kept in
an OS word, `OS_S32`, so no allocation a call), then runs four heads against three keys at a time: `rt.vec_s32x4`,
assembled for x86-64 (AVX2 and FMA, two passes of eight lanes a block of 16, twelve accumulators, chunks of 1,024 bytes
so the second pass reads from the first level of the cache) and ARM64 (NEON, two passes of two registers, 24
accumulators). A group's 16 partial sums a score live in a buffer the call gives the kernel, so rows too wide for all the heads
to stay in the second level of the cache (more than `S32_HEADS`, 1.5 MiB, of heads) go in slices: each key is widened
once a slice and the partial sums go on from slice to slice, the same sums as one pass. `s32_def` in
compiler/rt/native/nn32.ail is the definition and runs when `hd` is not a multiple of 16.

One to three heads (a token of decode, or a few) go one head at a time against the keys as they are
(`rt.vec_s32h`): each key widened exactly as it is loaded, six keys at a time on x86-64 and four on ARM64, the same
partial sums and tree, so the same numbers. With so few heads widening keys into a buffer first would cost a second
pass over them for little reuse; with four heads or more the shared widening costs less. `s32h_def` is its definition.
On x86-64 it prefetches each key 16 KiB ahead (decode 4 threads 11.5 -> 12.8 tokens a second against 4 KiB).

Amended 2026-12-23: on x86-64, four heads or more also read F16 rows of 256 numbers or more as they are
(`rt.vec_s32x4h`: each eight numbers converted once as they are loaded, for the four heads), and BF16 rows up to 32
heads (`rt.vec_s32x4b`). A runner calls with about 64 tokens, so a 512-token prompt widened every weight eight times into the
buffer, 13% of a 1B F16 model's time. A `_singles` caller whose first head starts on a 32-byte boundary (6 numbers into
a large list) saves as much again: half the heads' loads straddle two cache lines otherwise. The numbers are the same bits. ARM64 keeps the buffer until it is timed.

`sc.scores32_f32(...)` takes `f32` keys (4 bytes a number) the same way: copied instead of widened, loaded as they are
in `vec_s32h`. Models keep small matrices in `f32` (routers, Gemma 3n and 4 input gates and projections) that a runner
multiplies by the same tokens.

## Options considered

### Option A — a single-precision form of `scores_f16` with `attend_f16`'s dot (chosen)
- **Pros:** the call shape runners already use; 8 lanes of fused multiply-adds; the definition of a score already in
  the spec; same bits on both targets, so a runner's output does not depend on the machine.
- **Cons:** two more methods; not the `float` path's numbers (about 1e-6 relative): a runner opts in.

### Option B — `Tensor[f32]` matrix products
- **Pros:** general.
- **Cons:** the rows would be copied into tensors every pass; `std.tensor` has no half-precision operand.

### Option C — fused multiply-adds inside `scores_f16`
- **Cons:** changes `type.bytes.38`'s bits, which ail-llm's exact mode checks against its reference.

## Consequences

- ail-llm's `--act 8` prompt passes use it for F16 and BF16 weights: cloud x86-64 VM, 4 threads, 402-token prompt,
  Qwen2.5 1.5B F16 35.7 -> 55-63 tokens a second, BF16 34.1 -> 51-56 (llama.cpp AVX2 84-92 and 83.5); 1 thread F16
  12.4 -> 19.6 (llama.cpp 23.5).
- One head (x86-64 cloud VM, 1 thread, F16 rows from memory): 30 GB/s of keys against 13 for `scores_f16`.
- The kernels keep ymm8 to ymm13 (x86-64) and d8 to d15 (ARM64, through kernels_save.ail).
- tests/native/run/nn_scores32.ail checks 603 calls (several chunks of keys and blocks of heads, one to three heads and `f32` keys among them) against a reference in AIL, natively and for ARM64 under qemu.
