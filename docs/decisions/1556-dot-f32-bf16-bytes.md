# 1556. Dot products against single and bfloat16 numbers in bytes

- **Status:** Accepted
- **Date:** 2026-12-09
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** Standard library (bytes), model runners
- **Spec rules:** type.bytes.63, type.bytes.64

## Context

`xs.dot_f16_le(b)` (type.bytes.22, [ADR 1331](1331-f16-stores-and-map-hints.md)) multiplies a list of floats by
half-precision numbers stored in `bytes` without widening them into a list. ail-llm also keeps F32 and BF16 weight
rows in mapped files (kksimp/ail#2500). For those it had to call `b.f32s_le(at, n)` (a `List[f32]`, then a `map` to
`float` for `dot`) or `b.bf16s_le(at, n)`, allocating a list per row. Measured on the cloud x86-64 container (best of
3, ns per multiply-add): F32 row by `f32s_le`, `map`, `dot`: 1.85 at n = 1024; BF16 row by `bf16s_le`, `dot`: 0.52.

## Options considered

### Option A — `dot_f32_le` and `dot_bf16_le`, the shape of `dot_f16_le` (chosen)
- **Pros:** one pattern for the three storage widths; same bits as `dot` of the widened list (std.tensor.5 order);
  slices read in place; the existing `vec_dot16` kernel gains two load forms (x86-64 `vcvtps2pd` from memory, or
  `vpmovzxwd` and `vpslld` 16; ARM64 `fcvtl`, or `shll` by 16). 0.129 and 0.187 ns per multiply-add at n = 1024
  (14x and 2.8x).
- **Cons:** two more list methods (off the card, as `dot_f16_le` is).

### Option B — one method with a format argument (`xs.dot_le(b, "bf16")`)
- **Pros:** one name.
- **Cons:** a string decides the element width at run time, so a typo is a trap rather than a check error; it differs
  from `dot_f16_le`, which stays.

### Option C — make `f32s_le` and `bf16s_le` cheaper and keep `dot`
- **Pros:** no new method.
- **Cons:** still a list per row; the allocation and the extra pass are the cost being removed.

## Decision

Add `xs.dot_f32_le(b)` (4 bytes a number) and `xs.dot_bf16_le(b)` (2 bytes) on `List[float]` and `List[f32]`, defined
as `dot` of the widened numbers, with the trap, slice and `f32` rounding rules of type.bytes.22.

## Rationale

AI understanding and readability come first: the names follow the existing `dot_f16_le`, `f32_le` and `bf16_le` names
directly, and the definition is one sentence in terms of `dot`. Speed: no allocation, and the widening is folded into
the existing kernel's loads.

## Consequences

- ail-llm can multiply F32 and BF16 rows in place; whether and where it does is ail-llm's call.
- The issue also noted that `b.f32s_le` returns `List[f32]` while `f16s_le` and `bf16s_le` return `List[float]`. This
  is kept: an `f32` holds a single exactly, so `List[f32]` is the lossless element type for it, and AIL has no `f16`
  or `bf16` scalar type, so their bulk reads widen to `float`. Changing `f32s_le` would break existing programs for no
  gain; `dot_f32_le` removes the main reason to widen.

## Rejected alternatives

- Option B: a string-chosen width moves a check-time error to run time and departs from `dot_f16_le`.
- Option C: keeps the per-row list this change exists to remove.
