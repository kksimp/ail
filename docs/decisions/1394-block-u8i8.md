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

## Amendment 2026-11-30: the kernels (stage 2)

- **x86-64.** `rt.vec_blk_u8i8_{1,4,8,16}_dp` (and `_dz`, the EVEX form for AVX512-VNNI only) in compiler/x64/kernels_dp1.ail: the weights are
  unsigned bytes already, so no split: one token takes 32 bytes a step (`vpdpbusd` into ymm0, folded to one sum a group); 4, 8 and 16
  tokens broadcast 4 weight bytes and `vpdpbusd` them against the 4 columns of every lane (as `rt.vec_blk_u4i8_*_dp`, no fold).
  Used where `(g & 31) == 0` and the CPU has VNNI; otherwise the AIL definition.
- **ARM64.** `rt.vec_blk_u8i8_{1,4,8,16}_mm` (compiler/a64/kernels_dp1.ail): `usdot` (one token, 64 bytes a pass on four accumulators)
  and `sudot` by element (tokens: the weight bytes are the unsigned element, the activations the signed vector), both FEAT_I8MM,
  so used where `mm_ok()` and `(g & 15) == 0`. Cores with `sdot` and no I8MM (the M1) use `rt.vec_blk_u8i8_{1,4,8,16}_dp`: the weights are xor 0x80 (`w - 128`) and the
  activation sum is a second `sdot` against 0x80 bytes (-128), taken off the first accumulator, so the sum is `sum(w * x)` exactly (twice the
  `sdot`s of the `usdot` form). `Asm.vsudot_elem` is new; it has no encoder golden
  (no reference assembler here): qemu with `-cpu max` runs the kernel (27 translation blocks hit) with exact sums, and with `AIL_I8MM=0`
  and `-cpu cortex-a76` the AIL definition gives the same integers.
- **Measured** (x86-64 cloud Xeon, `tools/perfbench/micro/block_u8_mem.ail`, 512 rows of 768 bytes resident, groups of 64): one
  token 28.4 GMAC/s (AIL loop 0.44); 4 tokens 12.7 (0.43; the 128-bit step is the narrow case); 16 tokens 113 (0.16). From memory
  (96 MiB): 13.0, 15.4 and 51.4. M2 timings are for the Mac bench.
- **Rejected:** a widening `vpmaddubsw` form (saturates at 255 * 127 * 2); `usdot` without I8MM (does not exist).
