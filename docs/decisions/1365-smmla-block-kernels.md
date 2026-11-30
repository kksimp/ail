# 1365. `smmla` (FEAT_I8MM) form of the four-token `block_u4i8` kernel on ARM64

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-11-29
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer made ail-llm speed top priority and asked for more lanes on it (kksimp/ail#1698)
- **Topic:** 04 — Types
- **Spec rules:** none new; [type.bytes.24](../spec/04-types.md) and [type.bytes.30](../spec/04-types.md) give the same integers as before
- **Relates to:** [ADR 1347](1347-dot-product-one-token-kernels.md), [ADR 1344](1344-block-q-multi-token.md), [ADR 1333](1333-bytes-block-nibble-product.md), [ADR 0006](0006-arm64-baseline-v8-2.md)

## Context

Prompts run the multi-token kernels (4 to 16 token lanes) and are bound by compute, not by memory. They use `sdot` by element:
16 multiply-adds an instruction. `smmla` does two rows of 8 weights against two tokens' 8 columns, 32 multiply-adds into a 2 by 2
block of words (FEAT_I8MM: M2 and later, ARMv8.6; not the M1).

## Decision

- **Where it is used (after the M2 bench of 5c345ba0).** `rt.vec_blk_u4i8_mm` only, and only at 4 tokens (`bblock_u4i8` with
  `tw == 4`). On the M2: 4 tokens 112 GMAC/s against 93 to 101 for `sdot`; 8 tokens 108.4 against 108.9 (a tie); 16 tokens 91
  against 118 (worse); Q4_0 and Q8_0 multi-token 55 against 110 and 107 (half). `rt.vec_mq40_mm` and `rt.vec_mq80_mm` stay
  in the tree, tested but not called (`bmq` uses the `sdot` kernels); a faster operand layout may revive them.
- **Kernels** `rt.vec_blk_u4i8_mm`, `rt.vec_mq40_mm` and `rt.vec_mq80_mm` (compiler/a64/kernels_mm.ail; AIL definitions
  in compiler/rt/native/bdp.ail), `rt.vec_blk_u4i8_mm` chosen where `mm_ok()` is true and `tw == 4`; the `sdot` kernels of ADR 1347 and ADR 1344 stay as the
  fallback, the `smull` kernels under them. The sums are exact in 32 bits and are the same integers, so goldens match bit for bit.
- **Shape.** Tokens are taken 4 at a time (a quarter of a 16-lane block): their 8-column operands come from the `block_i8`
  layout (4 columns of every lane in a word) as two `zip` of two column groups, once for 8 weight rows. A row pair's 16
  weight bytes per row become four 8-column registers by `zip` of the doublewords (the low nibbles first, then the high
  ones; Q4_0 less 8; for Q8_0 the first and the second 16 bytes). Eight rows (four pairs) share the activations, then
  pairs, then an odd last row paired with itself (row stride 0) whose second row is not stored. The weights are read in
  place, in file layout (no repacking), so the operand `zip`s are the price; they are amortized over 8 rows.
- **Detection.** `i8mm_ok`: macOS `sysctlbyname("hw.optional.arm.FEAT_I8MM")`, Linux `AT_HWCAP2` bit 13; Windows and x86-64
  never. The answer rides in the cached slot 72 (`DOTPROD_OK` is 4: dot product and `smmla`). `AIL_I8MM=0` in the
  environment turns `smmla` off (read with `env_raw`, no policy), for benchmarks and tests of the `sdot` kernels.
- Not done: one-token kernels (`smmla` needs two tokens), Q4_K (`rt.vec_mq4k_dp` unchanged), x86-64 (AVX-VNNI has no matrix form).

## Rejected alternatives

- **Repacking the weights or `block_i8` for `smmla`.** The weights are the file's (a 4 GiB model is not copied) and the layout
  of `block_i8` is shared with the `sdot` kernels and ail-llm.
- **`usmmla`.** A nibble is 0 to 15 and fits a signed byte, so `smmla` is exact with one instruction for every kernel.

## Measurements

Checked for exactness only, under qemu aarch64 (the `smmla` kernels executed with the default CPU, the `sdot` ones with
`-cpu cortex-a76`, rows 1 to 19, tokens 3 to 16, the extremes): `bytes_block4`, `bytes_block_q`. M2 timings: the pull request
(`/mnt/project-files/i8mm/mac-bench.sh`).
