# 1343. `fs.fold_planes(src, tw, k, planes)`: the digit planes of a block product read back in one pass

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-11-29
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer made ail-llm speed top priority (kksimp/ail#1687)
- **Topic:** 04 — Types
- **Spec rules:** [type.bytes.29](../spec/04-types.md)
- **Relates to:** [ADR 1333](1333-bytes-block-nibble-product.md), [ADR 0941](0941-data-range-loop-guards.md)

## Context

Issue #1687: after `out.block_u4i8` a model runner reads `out` back as three base-256 digit planes per token and sums
`d0 + 256 * d1 + 65536 * d2` to a `float`. The scalar read costs about as much as the kernel (255 ns a row against
330 ns, x86-64, the issue's repro). The first part of the issue (the range scan after each call) is fixed in the
compiler (PR #1688).

## Decision

- **`fs.fold_planes(src, tw, k, planes)` on a `List[float]`.** `src` is read in blocks of `tw` elements; element
  `b * k + j` of `fs` is the `float` of the wrapping sum over the planes of `src[b * tw + planes * j + p] << (8 * p)`.
  `fs` is the receiver and the output, as for `block_u4i8`: cleared, filled, its room kept. `planes` 1 to 4.
- **Runtime body in AIL** (`compiler/rt/native/fold.ail`), no assembled kernel: one pass, wrapping arithmetic, no range
  guard and no bounds checks (the call checks its arguments once). It is the same code on every target.
- **Measured** (x86-64, one core, the repro, 5 tokens, 3 planes, 4 rows a call): the flat checked read adds 255 ns a
  row on a 348 ns kernel; `fold_planes` adds about 145 ns.
- Experimental in 0.3.

## Rejected alternatives

- **A `block_u4i8` variant that sums the planes itself.** It bakes the digit scheme of one runner into the kernel and
  needs assembly on both targets; the fold is a separate step that any plane count can use.
- **`out` as a `List[float]`.** The sums must stay exact integers for the other users of the call (`type.bytes.24`).
- **A vector kernel now.** Not measured to be needed; the fold is 40% of the kernel's time and the strided gather of a
  few lanes of 16 is not a clean vector load. Left for a follow-up if profiles ask.
