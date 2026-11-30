# 1394. `block_u8i8`: the block product for 8-bit rows (MLX 8-bit, Q8-style), read in place

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); ail-llm speed ask #1799 item 4
- **Topic:** 04 — Types
- **Spec rules:** [type.bytes.47](../spec/04-types.md)
- **Relates to:** [ADR 1333](1333-bytes-block-nibble-product.md), [ADR 1347](1347-dot-product-one-token-kernels.md), [ADR 1365](1365-smmla-block-kernels.md)

## Context

`out.block_u4i8` covers 4-bit rows. MLX 8-bit models store one unsigned byte a weight with a scale and bias a group, and
today they take the one-token `dot_u8i8` path, so a prompt reads every weight once a token.

## Decision

- `out.block_u8i8(w, xt, rb, g, r0, r1)` has the signature, lanes (`tw` 1, 4, 8, 16 from `acts.block_i8(rb)`), output
  layout and traps of `block_u4i8`; a row is `rb` bytes (not `rb / 2`), a group `g` bytes; the sum is
  `sum(w.u8(row*rb + grp*g + j) * acts.i8(...))`, exact in 64 bits. `w` is read in place as a slice.
- Stage 1 (this change): checker, lowering, trap codes and an AIL definition (`rt.bblock_u8i8`) that run on every target
  with the same integers. Stage 2 (a follow-up): kernels, x86 AVX-VNNI `vpdpbusd` (unsigned times signed), and ARM
  `usdot` where I8MM exists, else `sdot` on the bytes xor 0x80 with a correction of 128 times the activation sum.
- Tests: `bytes_block8` (shapes, row windows, the extremes, a reused list) and `bytes_block8_trap`.

## Rejected alternatives

- Widening the 8-bit rows to nibble form: loses the high bits; not exact.
- One method with a bits argument: a runtime branch in the hot call and a worse diagnostic; two names read clearly.
