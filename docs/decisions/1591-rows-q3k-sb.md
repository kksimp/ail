# 1591. `ys.rows_q3_k_sb`: Q3_K rows with one activation scale a super-block, the same bits everywhere

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-13
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer's call of 2026-12-13 that ail-llm's prompts reach llama.cpp's speed first
- **Topic:** 04 — Types
- **Spec rules:** [type.bytes.81](../spec/04-types.md)
- **Relates to:** [ADR 1590](1590-rows-q6k-sb.md), [ADR 1567](1567-rows-q3k-q2k.md)

The ADR and spec rule numbers are provisional; the integrator assigns them.

## Context

ail-llm's 8-bit prompt mode runs Q3_K rows through `rows_q3_k` (`vec_rq3k` for token lanes), which takes an activation scale
and a rounding correction for every group of 16 and folds each group in double. On a Q3_K_S file that kernel was 76% of a
450-token prompt pass, about 30 GMAC/s a core on the cloud x86-64 box, and the prompt ran at a third of llama.cpp's speed.
llama.cpp quantizes activations with one scale per 256 and joins the Q3_K group scales in integers. ADR 1590 made that form
for Q6_K (`rows_q6_k_sb`); Q3_K has the same group layout.

## Decision

Add `ys.rows_q3_k_sb(w, xt, sx, nb, r0, r1)`: `rows_q6_k_sb`'s arguments, order and precision on Q3_K super-blocks.
`isum = sum(scale * v)` is exact in integers (below 2^24 in magnitude), and the fold is `acc = acc + (d * sx) * isum` in
double, super-block after super-block from 0.0, so the results are the same bits on every target and for a token alone or in
lanes.

- x86-64 lanes: `rt.vec_rq3s` is `rt.vec_rq3k`'s body with `rq6k_group`'s `sb` form (`vpmulld` by the broadcast scale into
  two `isum` registers; without VNNI `vpmaddwd` by the scales as words, as `vec_rq6s_a2`) and one double fold a super-block.
- x86-64 one token: `rt.vec_rows4q3s`, `vec_rows4q6f`'s shape on Q3_K (four rows, `vphaddd`, `vpermd` of the scales).
- ARM64: `rt.vec_rq3s` (lanes, `mla` by scale element) and `rt.vec_rows4q3s` (a row at a time, `addp` of four groups' `sdot`
  sums, `mla` by four scales).
- The last rows, and targets without the kernels, run the AIL definition.

## Measured

Cloud x86-64 (Xeon, AVX512-VNNI), one thread, 1,536 rows x 6 super-blocks:

| tokens | `rows_q3_k` | `rows_q3_k_sb` |
|---|---|---|
| 16 | 1,027 us | 553 us (1.86x) |
| 8 | 585 us | 376 us |
| 4 | 361 us | 253 us |
| 1 | 142 us | 98 us |

AVX2 only (`AIL_VNNI=0`), one token: 153 → 112 us. Not yet timed on the M2.

## Consequences

- `tests/native/run/bytes_rows_q3ksb.ail` checks 216 cases (one token, 1-16 tokens in lanes, 1, 2 and 7 super-blocks, row
  counts on and off a multiple of four) bit for bit against a reference built from `sums_q3_k`, on VNNI, AVX2, the AIL
  definition (`AIL_ROWS4=0`) and ARM64.
- The output differs from `rows_q3_k` (other activation scales, no rounding correction); ail-llm uses it only in its 8-bit
  mode, which may change output.

## Rejected alternatives

- **Keeping the per-group activation scales.** Their fold is what caps `vec_rq3k`; the correction term is not an integer.
- **Folding the scales into the weights.** `scale * (q - 4)` reaches 128 and does not fit `vpdpbusd`'s unsigned bytes.
- **A single-precision fold.** One fold a super-block is a few percent of the kernel; double keeps every target equal.
