# 1557. Attention over a half-precision cache in single precision

- **Status:** Accepted
- **Date:** 2026-12-10
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** Standard library (bytes), model runners
- **Spec rules:** type.bytes.65

## Context

A model runner's CPU prompt attention over a half-precision cache (`scores_f16`, `softmax_rows`, `mix_f16`,
type.bytes.38, [ADR 1361](1361-decode-step-kernels.md)) is exact `float` arithmetic: `dot`'s 16 partial sums with no
fused multiply-add, `exp` in `float`, about 2 multiply-adds a cycle. Profiled in ail-llm at about 4,500 prompt tokens,
`vec_dot16hx2` and `vec_mix16h` were about 70% of attention and attention about 47% of prompt time; the cache was not the
limit, the arithmetic was. Two earlier tries failed: `Tensor[f32]` products per tile rebuilt the keys as tensors every
block, and wide `float` forms of `scores_f16` and `mix_f16` were bound by loads and conversions.

## Decision

`out.attend_f16(q, qb, rows, hd, n0, grp, ks, kb, step, vs, vb, scale)` (type.bytes.65) does a whole block of query rows
in one call: the blocks of the cache are a `List[bytes]` of keys and one of values, row `r` reaches `n0 + r / grp`
positions (one token's heads, or a tile of tokens times heads, with the causal limit), and every number is an `f32`:
scores with 16 fused partial sums, an online softmax block by block with `exp32` (std.gpu.26) one operation at a time,
and outputs fused in position order. One assembled kernel, `rt.vec_att32`, runs the call on x86-64 (AVX2 and FMA, eight
lanes) and ARM64 (NEON, four lanes); `att32_def` in compiler/rt/native/att32.ail is its definition and runs for an `hd`
that is not a multiple of 16. Each block's keys are widened once, and its values widened and transposed to position by
position once, for all rows of the call, into one scratch allocation a call; no allocation a block.

The order of every operation is fixed, so the bits are the same on both targets and on the definition
(tests/native/run/att32.ail, x86-64 native and ARM64 under qemu). Each row is computed alone, so a runner gets the same
bits for a token whether it is decoded alone or in a prompt block's tile. The results are not the `float` path's: a
runner opts in.

## Options considered

### Option A — one call a block of rows, f32 with FMA, online softmax (chosen)
- **Pros:** 8 (x86-64) or 4 (ARM64) lanes of fused multiply-adds instead of 4 or 2 lanes of separate ones; the keys
  and values widened once for all rows; one call a tile, so no per-block call, slice or list; the online softmax needs
  no row of scores in memory; defined bits on both targets.
- **Cons:** a method with twelve arguments, specific to a model runner's cache layout (as type.bytes.38 is); not the
  exact path's numbers (about 1e-6 relative).

### Option B — `f32` forms of `scores_f16`, `softmax_rows` and `mix_f16`
- **Pros:** the shapes runners know.
- **Cons:** a call a block of 16 positions; scores and weights go through a `List` of doubles each block; the transpose
  of the values for every block would be paid again for each call.

### Option C — fused multiply-adds in the `float` kernels
- **Pros:** the existing methods.
- **Cons:** changes the bits of type.bytes.38, whose results ail-llm checks against its reference; at most 4 lanes on
  x86-64 and 2 on ARM64.

## Consequences

- ail-llm runs it under `AIL_LLM_CPU_ATT=f32`, for a prompt block's tiles and for one token.
- The kernels keep ymm8 to ymm13 (x86-64) and v8 to v15 (ARM64), which AIL keeps across a call.
- Measurements are in the ail-llm change that uses it.
