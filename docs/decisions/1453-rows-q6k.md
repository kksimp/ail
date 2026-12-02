# 1453. `ys.rows_q6_k`: one token of Q6_K rows, the sums and the fold in one call

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-01
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer set beating llama.cpp's CPU decode at Q4_K_M as the target
- **Topic:** 04 — Types
- **Spec rules:** [type.bytes.54](../spec/04-types.md)
- **Relates to:** [ADR 1452](1452-rows-q4k-fused.md), [ADR 1350](1350-k-quant-block-sums.md), [ADR 1346](1346-rows-fold-kernels.md)

## Context

About 27% of a Q4_K_M file is Q6_K (half the `ffn_down` tensors, `attn_v`, the output head). ail-llm runs those rows as
`sums_q6_k` per row and plane and folds the sixteen groups of each super-block in AIL. On x86-64 one 1536 x 8960 product
(11 MB) took 4100 to 4900 us; the sums alone take about 720 us, so the AIL fold dominates.

## Decision

- **New method** `ys.rows_q6_k(w, xt, sx, cx, nb, r0, r1)` on a `List[float]`, one token: `xt` is one plane
  (`block_i8(256 * nb)`) with `cx` set, or the three digit planes as they are (`3 * 256 * nb` bytes) with `cx` empty. `sx`
  and `cx` hold one number a group of 16 inputs (`16 * nb`). With `s = d * scale`, one plane adds each group as
  `acc = acc + s * (sx * v + cx)`; three planes add the groups in pairs as `acc = acc + (sa * sx_a * va + sb * sx_b * vb)`,
  `v = s0 + 256 * s1 + 65536 * s2`. These are ail-llm's expressions, so its results do not change.
- **Kernels** `rt.vec_rows4q6_1` and `rt.vec_rows4q6_3` (compiler/x64/kernels_rows4q6.ail with `vpdpbusd`,
  compiler/a64/kernels_rows4q6.ail with `sdot`) take four rows: the 6-bit weights are rebuilt from `ql` and `qh` as `q` (0 to
  63), dotted with the activations, and 32 times each group's activation sum is subtracted, giving `sum((q - 32) * x)`
  exactly; `s` is computed once per super-block for the four rows; each term is one rounded operation in the order of the
  AIL definition (`rows4q6_def`, compiler/rt/native/rows_q6k.ail). Same gate as ADR 1452 (`rows4_ok`, `AIL_ROWS4=0`).
- Traps: `xt` neither one nor three planes, `sx` not `16 * nb` long, `cx` not `16 * nb` (one plane) or not empty (three).

Measured (`tools/perfbench/micro/rows_q6k.ail`, x86-64, one thread, 1536 x 8960): ail-llm's loop 4100 to 4900 us with one
plane and 4850 us with three; `rows_q6_k` 930 to 1150 us and about 1540 us. Same bits on x86-64 and ARM64 (qemu).

## Rejected alternatives

- **Extending `rows_q4_k`'s scheme (one number a super-block).** ail-llm scales the activations per group of 16 for Q6_K;
  another granularity would change its results.
- **Subtracting 32 from each weight before the dot product.** The weights would be signed, and `vpdpbusd` needs one
  unsigned operand; subtracting 32 times the activation sum once per group is exact and cheaper.
- **Several tokens in the first change.** Decode is one token; prefill came in a second change the same day (below).

## Amendment (2026-12-01): several tokens, and the multi-token Q4_K fold

- `rows_q6_k` takes `k` tokens (up to 16) in the lanes of `block_i8`, as `rows_q4_k` does (one lane a token with `cx`, three
  without): `block_q6_k`'s sums of a chunk of rows, the planes joined (`vec_join3`), then the fold in token lanes,
  `rt.vec_fold_q6kk` (x86-64 four tokens a `ymm`, ARM64 two a `v.2d`; definition in compiler/rt/native/rows_q6kk.ail), each
  lane the bits of the one-token expressions.
- `rows_q4_k` for two or more tokens folds in token lanes too, `rt.vec_fold_q4kk` (compiler/rt/native/rows_q4kk.ail), in
  place of the scalar AIL fold of ADR 1346; same bits.
- Measured (`tools/perfbench/micro/rows_kq_prefill.ail`, x86-64, one thread, 16 tokens): Q4_K 8960 x 1536 from 6771 us to
  about 2620 us (163 us a token, the block sums alone 171 us); Q6_K 1536 x 8960 9920 us (620 us a token), bound by the
  multi-token Q6_K block sums (about 740 us a token), the next target.
