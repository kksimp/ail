# 1437. Fused `rows_u4i8` kernels, the lanes of several tokens, and the assembled packing

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-01
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer made ail-llm speed top priority and
  asked for the draft #1955 to be finished
- **Topic:** 04 — Types
- **Spec rules:** [type.bytes.51](../spec/04-types.md), [type.bytes.52](../spec/04-types.md)
- **Amends:** [ADR 1389](1389-multi-token-fold-exact-mode.md)
- **Relates to:** [ADR 1346](1346-rows-fold-kernels.md), [ADR 1347](1347-dot-product-one-token-kernels.md),
  [ADR 1410](1410-block-u4i8-three-planes.md), [ADR 1411](1411-pack-planes-pack-i8.md)

## Context

Decoding one token in ail-llm is the block product of packed 4-bit weights followed by the scale fold (`rows_u4i8`,
ADR 1346). Run as two steps, the sums go to memory and the fold reads them back; for several tokens (drafts, prefill) the
weights are read again for every group of four tokens, and the activation packing (ADR 1411) was AIL code. A prototype from
the ail-llm project (draft PR #1955, issues #1884, #1885, #1799, #1887) fuses these and measured, with the same token ids:
M2, 4 threads, one token, 8-bit activations 35.3 to 21.6 ms; x86-64 cloud exact decode 7.3 to 16.0 tok/s.

## Decision

1. **Fused one-token rows.** When `rows_u4i8` has one token, at least four rows, `g` a multiple of 32 and a multiple of 4
   groups a row, and the CPU has AVX-VNNI (x86-64) or `sdot` (ARM64), four rows run in one assembled kernel
   (`rt.vec_rows4_h1/_h3/_b1/_b3`: half or bfloat16 scales, one plane or three) that reads the weights once, splits the nibbles
   once, and folds in place. Each row's float is the chain of the definition (`acc = acc + term`, every multiply and add on its
   own, never fused), so the bits equal the two-step path; the rows left over take the old path.
2. **The raw three planes as `xt`.** `rows_u4i8` accepts the output of `pack_planes` as it is (`6 * rb` bytes, one token,
   `cx` empty), joined in the kernel (`s0 + (s1 << 8) + (s2 << 16)`), so ail-llm need not call `block_i8` for one token.
3. **Lanes of several tokens.** `acts.block_i8_lanes(k, g, planes)` lays out 1 to 16 tokens (1 to 8 with three planes) for one
   pass over the weights; `rows_u4i8` with such an `xt` splits a row's weights once and dots every token's lanes against them
   (`rt.vec_rows4k_*`), each token's terms added in its own group order, so a token gets the bits it gets alone.
4. **Assembled packing.** `pack_planes` and `pack_i8` call kernels (x86-64; ARM64 with `frinta`) for groups that are a
   multiple of 16 inputs; the expressions are those of ADR 1411.
5. **`bytes.rows_fused()`** says whether the kernels of 1 and 3 are assembled here (`type.bytes.52`); `AIL_ROWS4=0` in the
   environment turns the fused paths off, for A/B timing (the slot `DOTPROD_OK` carries the mark in bit 3, `dp_level` is the
   value without it).
6. New trap codes of `rows_trap`: 9 (`block_i8_lanes` with a `g`, `k` or `planes` that does not fit) and 10 (`acts` not the
   bytes of 1 to 16 tokens), both named in `type.bytes.51`.

Where the CPU has neither instruction set, or `rows_fused()` is false, every call runs the code of ADR 1346 and ADR 1389: the
same floats, slower. There is no precision choice: the fused kernels are not allowed to differ from the definition by a bit
(tests/native/run/bytes_rows4.ail and bytes_rows4k.ail compare each against the two-step or one-token call, 1,280 cases).

## Rejected alternatives

- **Rewriting `rows_u4i8` as one function that always fuses.** The kernels need AVX-VNNI or `sdot`; other CPUs keep the AVX2
  and generic paths, so the fused path stays a dispatch.
- **A float-lane fold (group sums kept in vector floats).** Faster in C, but it changes the add order of the definition, so the
  bits would differ from the scalar path and between targets.
- **An EVEX form for CPUs with AVX512-VNNI only, an `i8mm` form, groups of 16 bytes, Windows kernels.** Left for later; those
  CPUs and shapes run the existing path. (Groups of 16 bytes: see the amendment.)

## Consequences

Measured on x86-64 (cloud Xeon, AVX-VNNI, one thread, 1,536 rows of 1,536 columns, `tools/perfbench/micro/rows4.ail`): one token
65 us (one plane) and 122 us (three planes) fused, against 145 and 303 us with `AIL_ROWS4=0`. Several tokens in lanes against that many
one-token calls: slower at 2 and 3 tokens (136% and 115% with three planes), faster from 4 (80%, then 73% at 5, 64% at 8). Without
the assembled kernels the lanes run the AIL definition, about 100 times slower than one-token calls, so `rows_fused()` is how a
program chooses; it is false on CPUs with neither AVX-VNNI nor `sdot`.

The prototype is the work of the ail-llm side (kksimp/ail#1955, branch kept). Mac gate, selftest and a decode A/B against
`AIL_ROWS4=0` run before the PR merges. `rows_u4i8_f32` (ADR 1417) is unchanged.

## Amendment, 2026-12-23: groups of 16 bytes

`g` 16 (32 weights a group) runs in the same kernels, one token and lanes, on x86-64 (both forms) and ARM64; it took the
two-step path before. MLX files use such groups for all their matrices or for the experts of a mixture. A group is then one
step on 16-byte vectors (`rows4_half`, `rows4k_chunk` with 4 steps a half), so nothing past it is read, and `block_i8_lanes`
lays out 8 steps a group in place of 16. It takes `k` of at least 64 columns: below that the length of the lanes could not be
told from that of `block_i8`. The floats are those of the definition, as before.

Rejected: names of their own for these kernels. The size of a group is known at the call, and one compare a group chooses the
step, so the 14 kernels and their `_a2` forms stay one set.

Measured on x86-64 (cloud Xeon, AVX-VNNI, one thread, 8,960 rows of 1,536 columns, `tools/perfbench/micro/rows4.ail 8960 32`),
fused against `AIL_ROWS4=0`: one token 564 against 1,333 us (one plane, bfloat16 scales) and 1,112 against 1,809 us (three
planes). The same rows in groups of 64 take 357 and 619 us. ARM64 was checked for equal floats under emulation, not timed.
