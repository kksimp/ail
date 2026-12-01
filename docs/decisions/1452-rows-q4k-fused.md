# 1452. One-token `rows_q4_k`: the block sums and the fold in one kernel, and the three digit planes as they are

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-01
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer set beating llama.cpp's CPU decode at Q4_K_M as the target
- **Topic:** 04 — Types
- **Spec rules:** [type.bytes.33](../spec/04-types.md)
- **Amends:** [ADR 1346](1346-rows-fold-kernels.md)
- **Relates to:** [ADR 1453](1453-rows-q6k.md), [ADR 1333](1333-bytes-block-nibble-product.md)

## Context

A Q4_K_M model spends most of a CPU decode token in Q4_K rows. ail-llm runs them as `sums_q4_k` a row and plane, then
the fold in AIL; `rows_q4_k` (ADR 1346) ran the block kernel into a scratch list and folded in AIL. On x86-64 (one thread,
8960 x 1536) that path took 864 us with one plane and 2280 us with three, against 360 and 680 us for the fused MLX rows of
the same size (`rows_u4i8`, type.bytes.52). The exact mode also had to lay the three digit planes out with `block_i8`.

## Decision

- **One token, four rows a kernel call:** `rt.vec_rows4q_1` and `rt.vec_rows4q_3` (compiler/x64/kernels_rows4q.ail with
  `vpmaddubsw`/`vpdpwssd`, compiler/a64/kernels_rows4q.ail with `sdot`/`mla`) compute each sub-block's sum, apply the 6-bit
  scales and mins in integers and fold `acc = acc + sx * (d * sumi - dmin * summs)` per super-block, every multiply and add
  rounded on its own in the order of the AIL definition (`rows4q_def`, compiler/rt/native/rows_q4k.ail), so the bits are
  those of the two-step path. They run where the fused MLX kernels run (`rows4_ok`; `AIL_ROWS4=0` turns both off).
- **Three raw planes accepted:** for one token `xt` may be the three digit planes concatenated (`3 * 256 * nb` bytes, `sx`
  one number a super-block); their sums are joined as `s0 + 256 * s1 + 65536 * s2`. No `block_i8` copy is needed.
- Several tokens keep the ADR 1346 path.

Measured (`tools/perfbench/micro/rows_q4k.ail`, 8960 x 1536, one thread):

| Target | Path | 1 plane | 3 planes |
|---|---|---|---|
| x86-64 | ail-llm's loop | 864 us | 2280 us |
| x86-64 | fused `rows_q4_k` | ~430 us | ~740 us |
| M2 | ail-llm's loop | 510 us | 1374 us |
| M2 | fused `rows_q4_k` | 286 us | 511 us |
| M2 | MLX fused `rows_u4i8` (reference) | 272 us | 445 us |

## Rejected alternatives

- **Sums to a scratch list, fold in a second kernel.** The sums of four rows fit in registers; storing and reloading them
  cost about a third of the call.
- **Building the packed scales with byte stores and one wide load (x86-64).** The loads waited on store forwarding and the
  kernel took twice as long; the scales are built in general registers and inserted with `vmovq`/`vpinsrq`.
- **Requiring `block_i8` for three planes.** It copies the token each call for nothing the kernel needs.
