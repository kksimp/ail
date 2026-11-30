# 1344. `out.block_q4_0`, `block_q8_0` and `block_q4_k`: the block sums of GGUF rows for a block of tokens

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-11-29
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer made ail-llm speed top priority and asked for the multi-token forms of the fixed kernels (kksimp/ail#1653)
- **Topic:** 04 — Types
- **Spec rules:** [type.bytes.30](../spec/04-types.md), [type.bytes.31](../spec/04-types.md)
- **Relates to:** [ADR 1336](1336-bytes-gguf-block-sums.md), [ADR 1333](1333-bytes-block-nibble-product.md)

## Context

Decode is bound by memory once the row kernel is a plain AVX2 one, so the tokens a pass over the weights serves are the lever
(#1653): a second token costs about 16%. ADR 1333 made that form for packed 4-bit weights in groups (`block_u4i8`), but GGUF
Q4_0, Q8_0 and Q4_K have a scale header in every block (18, 34 and 144 bytes), which a group of contiguous nibbles does not
describe, and Q4_K needs sub-block scales and the two nibble halves apart. The row kernels of ADR 1336 are one token a call.

## Decision

- **Three methods on `List[int]`, the receiver the output, as `block_u4i8`:** `out.block_q4_0(w, xt, nb, r0, r1)`,
  `block_q8_0` and `block_q4_k` for rows `r0..r1` of `w`, rows of `nb` blocks, against `xt` from `acts.block_i8(k)` (the layout
  of ADR 1333: tokens in the lanes, 4 columns of every token adjacent). The sums are exactly those of ADR 1336 for each token
  alone (`out[((row - r0) * nb + block) * tw + token]`, and for Q4_K `h`, 0 for `sumi` and 1 for `summs`, between block and
  token), so "a token alone equals a token in a block" holds bit for bit, and a lane past the last token is 0.
- **Weights read in place.** `w` is the whole matrix (or a slice of a variable or field, read in place as `dot_i8`); the rows are
  named by `r0` and `r1`, so no row is copied.
- **Kernels.** The AIL bodies of `rt.vec_mq40`, `rt.vec_mq80` and `rt.vec_mq4k` (`compiler/rt/native/bmq.ail`) are the definitions;
  x86-64 AVX2 and ARM64 NEON kernels run for 4, 8 and 16 lanes (one token is the row kernels of ADR 1336, row by row): the 4 weights
  of a column group broadcast against the `tw * 4` activation bytes (`vpmaddubsw` for nibbles, widened words for Q8_0, whose
  signed products `vpmaddubsw` saturates), so no horizontal reduction is needed and the weights stay in the file's layout.
- **Dot product instructions on ARM64 for Q4_K.** The first NEON kernels widen with `smull` and `sadalp` (4 instructions for 16
  multiply-adds, and the activation sums again for every row); on a Mac that gave 28 to 33 GMAC/s for Q4_K at 4 to 16 tokens. `rt.vec_mq4k_dp`
  uses `sdot` by element (one instruction for 16 multiply-adds, the min times the activation sum folded in by a second `sdot` against the
  sub-block's min in every byte), chosen at run time by `dotprod_ok` (macOS: always; Linux: AT_HWCAP ASIMDDP, read as `sha_hw_ok` reads
  its bit), with `rt.vec_mq4k` the kernel where it is absent. This is the "later dispatch level behind the same method" of ADR 1326; the
  results are the same integers.
  `rt.vec_mq40_dp` and `rt.vec_mq80_dp` do the same for Q4_0 (nibbles less 8 in signed bytes) and Q8_0: two weight registers per block, one
  `sdot` per column group and four tokens, no widening before the final 64-bit sums. The smull kernels stay for CPUs without the instructions.
- **Traps** (`type.bytes.31`): `nb` from 1 to 1048576, rows inside `w`, `xt` over `nb` blocks of columns, at most 134217728 sums.
- Experimental in 0.3. No new syntax or type.
- **One lane (2026-11-29).** With `tw` 1 the methods call the same row kernels as `sums_q4_0`, `sums_q8_0` and `sums_q4_k`, so the
  kernel time is equal. The cost that differs is the output: `block_*` stores every block's sum for the whole range, about 45% of the
  weight bytes read for Q4_0, and a new list that size pays page faults on its first call. Use one reused list and ranges of 16 to 64
  rows; measured on x86 (`tools/perfbench/micro/block_tw1.ail`, Q8_0 head, 248 MB) that is level with or faster than `sums_*`.

## Rejected alternatives

- **Extending `block_u4i8` with block headers.** One method with a stride, a header and a format switch is harder to read
  and check than three that each say their format; `block_u4i8` stays the format-free packed-nibble form.
- **A new activation layout.** `block_i8` already serves all formats; a second layout is one more thing to learn.
- **Per-token calls of the row kernels.** Each token re-reads the weights, which is the cost this form removes.
