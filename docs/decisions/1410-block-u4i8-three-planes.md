# 1410. `block_u4i8` with the three digit planes of one token: one pass over the weights

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); ail-llm speed ask #1885
- **Topic:** 04 — Types
- **Spec rules:** [type.bytes.24](../spec/04-types.md), [type.bytes.32](../spec/04-types.md)
- **Relates to:** [ADR 1333](1333-bytes-block-nibble-product.md), [ADR 1346](1346-rows-fold-kernels.md), [ADR 1347](1347-dot-product-one-token-kernels.md)

## Context

One token's activations are three 8-bit digit planes (the planes of type.bytes.29). The four lane form puts them in lanes
0 to 2 of a `tw = 4` block, a layout that costs a pack of the activations for every token and a word-wise kernel. The planes of
one token are in a one-token layout already; reading the weights once for the three is the aim (speed not yet measured).

## Decision

- `block_u4i8` and `rows_u4i8` (cx empty) accept an `xt` of `6 * rb` bytes: the three planes, each `block_i8(2 * rb)` of one
  token, one after the other. The output is that of the four lane form (sums in lanes 0 to 2, lane 3 zero), so callers
  and the fold are unchanged and the results are bit-identical.
- Kernel `rt.vec_blk_u4i8_p3_dp` (x86 AVX-VNNI, ARM `sdot`) for groups of a multiple of 32 bytes: each 32 (16) weight
  bytes are split once and meet the three planes' columns, six accumulators on x86, three on ARM. Other shapes and
  hosts without dot products pack the planes into the four lane form and take the existing path.
- Tests: `bytes_block_p3` (x86; aarch64 under qemu with and without I8MM).

## Rejected alternatives

- A new method name: the shape of `xt` already says it, and every caller keeps the same output.
- Interleaving the planes in one layout: costs a pack for every token; the one-token layout is what `block_i8` makes.

## Amendment 2026-12-04 (kksimp/ail#1885)

The ARM64 kernel (`compiler/a64/kernels_u4i8_3p.ail`) takes two rows a pass, so each activation load serves both: four `q`
loads a row per 16 weight bytes instead of seven, each `sdot` into an accumulator of its own. M2, one thread, block_p3 micro:
planes 37 to 38 ns a row (was 42 to 46), 1.38 times the four lane form (was 1.19). A one-row form in 32-byte steps with twelve
accumulators was tried first and was 3 to 7% slower: the kernel is bound by loads, not by `sdot` latency.
