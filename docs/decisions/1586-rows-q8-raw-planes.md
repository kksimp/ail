# 1586. One-token `rows_q8_0` on the three raw digit planes

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-13
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer's call of 2026-12-13 that ail-llm reaches llama.cpp's speed first
- **Topic:** 04 — Types
- **Spec rules:** [type.bytes.33](../spec/04-types.md)
- **Relates to:** [ADR 1346](1346-rows-fold-kernels.md), [ADR 1452](1452-rows-q4k-fused.md)

## Context

ail-llm's default (exact) activation mode splits each input into three `i8` digit planes, `x = x0 + 256 x1 + 65536 x2`. For one
token of a Q8_0 matrix it ran three `sums_q8_0` calls a row and folded the blocks in AIL, because `rows_q8_0`'s three-lane form
needs the planes interleaved by `block_i8`, and that interleave per token cost more than it saved on one thread. On Q8_0 files the sums were 45%
and the fold 34% of one-thread decode on x86-64, 17 tok/s against llama.cpp's 27. `rows_q4_k` already takes the raw planes
for one token (ADR 1452).

## Decision

`ys.rows_q8_0(w, xt, sx, cx, nb, r0, r1)` also takes one token's three planes as they are: `xt` of `3 * 32 * nb` bytes
(`x0 ++ x1 ++ x2`), `sx` one number a block, `cx` empty. Each block's term is `d * sx * v` with
`v = s0 + 256 * s1 + 65536 * s2`, added in order from 0.0: the bits of the three-lane form and of the AIL loop.

- x86-64: `rt.vec_rows4q8_3` (VNNI) and `rt.vec_rows4q8_3a` (AVX2): four rows a pass, each plane's four sums as in
  `vec_rows4q8`, converted to double and joined as `s0 + 256.0 * s1 + 65536.0 * s2` (exact: below 2^53).
- ARM64: `rt.vec_rows4q8_3`, the same on `sdot` sums, two doubles a register.
- The last rows, and `AIL_ROWS4=0`, run the AIL definition.

## Measured

Cloud x86-64 (Xeon, AVX512-VNNI), ail-llm exact-mode decode of 128 tokens, logits identical to the loop:

| file | threads | before | after |
|---|---|---|---|
| Q8_0, 3 sub-models with LoRA deltas | 1 | 16.5-17.9 tok/s | 26.6 |
| same | 4 | 36-41 | 47-49 |
| Q8_0 hybrid MoE | 1 | 20.4-22.4 | 23.7-24.0 |

## Rejected alternatives

- **Use the three-lane form for one token:** the per-token `block_i8` interleave made one-thread decode slower in ail-llm
  (16.0 to 13.75 tok/s on the first file), though faster on four threads.
- **A new method name:** the call is `rows_q8_0`'s three-lane form with another layout of the same numbers; `rows_q4_k` set the
  precedent of telling the layouts apart by `xt`'s length.

## Amendment (2026-12-22, recorded after the fact): `rows_q4_0` takes the raw planes too

#2757, landed on 2026-12-19 in chain175 (#2828). In the exact activation mode Q4_0 still made three `dot_q4_0` passes a row, one a
plane, and folded the block sums in AIL; on a Ryzen 5900X that was 4.8 tokens a second against llama.cpp's 15.8, one thread.
`rows_q4_0` now takes one token's three planes as `rows_q8_0` does, with the same term and the same order of additions. The
kernels (`vec_rows4q8_3q4`, and `_3q4a` for AVX2) decode each block's four rows of weights once for the three planes. On a cloud
x86-64 machine without VNNI, 1 thread went from 2.95 to 5.35 tokens a second.
