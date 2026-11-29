# 1333. `acts.block_i8(k)` and `out.block_u4i8(...)`: packed 4-bit weights against a block of tokens, tokens in the lanes

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-11-28
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer made ail-llm speed top priority (kksimp/ail#1598, issue #1653) and approved no new syntax or type for it
- **Topic:** 04 — Types
- **Spec rules:** [type.bytes.24](../spec/04-types.md)
- **Relates to:** [ADR 1326](1326-bytes-packed-nibble-dot.md) (`dot_u4i8`: the nibble split and the exactness argument are its), [ADR 1324](1324-bytes-integer-dot.md), [ADR 0005](0005-x86-64-baseline-v3.md), [ADR 0006](0006-arm64-baseline-v8-2.md)

## Context

Issue #1653: once the one-token row kernel is a plain AVX2 loop (ADR 1326), decoding is bound by the memory the weights are
read from, and the cores are two to three times faster than that memory. The lever is tokens per pass over the weights: a
second token costs about 16% more time, so drafted tokens (exact speculation) and batched requests become nearly free.
`dot_u4i8` handles one token a call, with a horizontal reduction in every call; a block of tokens wants the sums of all
of them from one read of a weight.

## Decision

- **Layout, `acts.block_i8(k)`** on `bytes` holding `t` tokens' `k` `i8` activations one after the other (`t` 1 to 16, `k` a
  multiple of 4). The result has `tw * k` bytes, `tw` = 1 for one token (the layout is the activations as they are: no copy, no padding), 4 for up to 4 tokens (xmm registers, one 16-byte load a step), 8 for up to 8 and 16 for more: column group `c / 4` holds
  `tw` lanes of 4 bytes, lane `l` the 4 columns `c..c + 3` of token `l` (0 past the last token). It is made once for a block
  and shared by every row of every matrix that takes those activations. The MLX evens-then-odds order is the caller's, as for
  `dot_u4i8`.
- **Product, `out.block_u4i8(w, xt, rb, g, r0, r1)`** on a mutable `List[int]`: `w` has rows of `rb` packed bytes, `g` bytes
  (a multiple of 4, at most 65536) make a group against `2 * g` columns (the low nibbles the first `g`, the high ones the next
  `g`, the rule of ADR 1326), `xt` is `block_i8(2 * rb)`. `out` is made `(r1 - r0) * (rb / g) * tw` long;
  element `((row - r0) * groups + group) * tw + token` is the exact `int` sum of that group for that token, equal to
  `dot_u4i8` of it. Weights stay in file layout: they are the broadcast side. The output list is the buffer: it is cleared and
  filled, keeps its capacity for the next call, and a call allocates nothing once it is big enough.
  **Why `List[int]`:** the sums are signed 32-bit numbers (at most `2 * 65536 * 15 * 128` in size), a `List[int]` reads
  as one with no conversion, and the kernel stores them already widened, so the buffer is read straight from AIL. A
  receiver that changes follows the pushes of a `List[u8]` (type.bytes.17), so no new calling form (`mut` arguments to a
  built-in) is needed.
- **In place.** `w` written as a slice of a variable or of a field (`m.w[a..b]`) is read where it is, as `dot_i8` does
  (slice bounds checked, type.bytes.4); the lowering (`lower_bblock.ail`) takes it before the arguments are made values.
- **Kernels** (`rt.vec_blk_u4i8_1`, `_4`, `_8`, `_16`; one call runs every group of every row, the loops are in the
  kernel, which reads its numbers from a block of words the runtime fills; `bblock_loops` and `bblock_body` in
  `rt/native/bblock.ail` are the definition). Calling the kernel for each group cost about 4 of the 8 ns a group took. The one-token kernel takes groups of a multiple of 16 bytes; another `g` runs the AIL definition (exact, slower). x86-64 AVX2: the 4 weight bytes of a step are broadcast to
  every lane, split with `vpand` and `vpsrlw`, and multiplied (`vpmaddubsw`, unsigned nibble times signed byte, never
  saturating: a pair is at most 3840 in size) by the column group of the low half and of the high half; the word sums
  fold into doubleword lanes (`vpmaddwd` by ones) every 4 steps (4 steps of 7680 stay under 2^15), where lane `l` is
  token `l`'s sum: no horizontal reduction. ARM64 NEON: the weight bytes repeat in every word lane and `smull`/`smull2`
  multiply them with 4 tokens' 16 bytes, `sadalp` adds the pairs into word lanes (two a token), `addp` joins them; `sadalp`
  widens, so nothing can overflow. `sdot` would halve the instruction count but is ARMv8.4 (optional in ARMv8.2, [ADR
  0006](0006-arm64-baseline-v8-2.md)), so it is a later dispatch level, as are AVX-VNNI, AVX-512 VNNI and AMX. Integer sums are
  exact, so a token in a block is that token alone, bit for bit, on every target (`tests/native/run/bytes_block4.ail`,
  checked under qemu).
- **Checks.** A `g`, a row range, an `xt` or a token count that does not fit is a trap of `type.bytes.24`, a compare and a
  cold block in the caller; one call is made when it fits.
- Experimental in 0.3. No new syntax or type.

## Measurements

x86-64 Linux (cloud Xeon at 2.3 GHz, one core), `tools/perfbench/micro/block_u4.ail`: 512 rows of 768 bytes (1,536 columns) in groups
of 32 bytes (an MLX group of 64), weights resident in the cache and passed as a slice, ns a row and billions of multiply-adds
a second counting every lane:

| tokens | lanes | ns a row | GMAC/s |
|---|---|---|---|
| 1 | 1 | 47 | 32 |
| 2 to 4 | 4 | 158 | 39 |
| 5 to 8 | 8 | 190 | 65 |
| 9 to 16 | 16 | 272 | 90 |
| 1, `dot_u4i8` a group | | 129 | 12 |

One token takes 47 ns a row against 129 for one `dot_u4i8` a group (2.7 times): the call and slice checks of a group are gone,
and a row's 24 group sums are made in one call. Sixteen tokens take 272 ns a row, 17 ns a token. The kernels are not
yet register-blocked over rows. ARM64 was checked for exactness under qemu only; no speed was measured there.

## Rejected alternatives

- **A block that is always 16 lanes.** At 2 to 8 tokens the lanes past the last token cost compute that decode, memory
  bound at one token, does not have: the width follows the token count (4, 8 or 16 lanes). Four lanes serve ail-llm's three
  activation planes of one token (a product a plane, joined by shifts) without 5 idle lanes.
- **Sums as `List[u32]` or `bytes` of `i32`.** `List[u32]` has no negative numbers, and `bytes` would be a fresh
  allocation a call (a row block is 10 KiB to 100 KiB) where the list is reused.
- **`mut` argument for the output (`block_u4i8(w, xt, ..., mut out)`).** The first built-in method with one: new checker and
  lowering rules for a convenience the receiver form already gives.
- **A list of `bytes` for the tokens.** One concatenated `bytes` is what the caller already has per token and costs no list
  of values; the count of tokens is `len / k`.
- **8-bit and 2-byte-plane activations now.** The issue's later levels (three planes to keep a 21-bit sum) are a layout of the
  caller's over these calls: one product per plane and the shifts in AIL, and integer sums keep that exact.
- **Row blocking, AVX-512 and AMX in this change.** Later dispatch levels behind the same two methods (ADR 0005).
