# 1652. `attend_f16_t`: attention over a half-precision cache with keys by feature

- **Status:** Accepted
- **Date:** 2026-12-19
- **Decided by:** AI (delegated, ADR 0076); number to be given by the integrator
- **Topic:** 04 — Types; bytes
- **Spec rules:** `type.bytes.99` ([04-types.md](../spec/04-types.md))

## Context

`attend_f16` (`type.bytes.65`, ADRs 1564, 1583, 1598) takes keys position by position and values feature by feature
(16 positions a feature), the layout ail-llm's cache has always had. Its kernels work the other way round: the scores
run the 16 positions of a block in vector lanes, so they want each feature's 16 keys together, and the outputs fuse a
position at a time, so they want each position's value together. Every call therefore widens and transposes every
block it reads, keys and values (8 x 8 transposes on x86-64, 4 x 4 on ARM64), for every row group of every head.

In a decode step a call has one row (or a group-query attention's few) over hundreds of blocks, so the transposes are
most of the call. On ail-llm's OLMoE decode on the 5900X attention was 14% of a token, about three times what reading
its cache costs, after the expert products, which already run at the memory's bandwidth. AIL PR 2822 fused the keys'
widening into their transpose and cut a one-row call by 17-20%; the transposes remained.

## Decision

`out.attend_f16_t(q, qb, rows, hd, n0, grp, win, ks, kb, step, vs, vb, vstep, scale, cap, alibi)` (`type.bytes.99`,
experimental) is `attend_f16` over a cache in the kernel's own layouts: key number `i` of position `t` of a block at
`kb + i * step + 2 * t`, value number `i` at `vb + t * vstep + 2 * i`. The definition is `attend_f16`'s, number for
number (each half widened exactly), so it gives the same bits; `att32_def` takes the new layout as form 3 of the call's
block (`blk[168]`).

- x86-64: the keys are widened (`vcvtph2ps`) straight to the scores' layout, two features an iteration, with no
  transposes; the values are widened row by row like a Q8_0 cache's. The prefetch takes the keys as one run.
- ARM64: the same with `fcvtl` and `fcvtl2`.
- A key block a row reaches must hold all 16 positions of every feature: the kernels widen whole vectors, and the
  lanes past a row's count are masked with minus infinity (a blend) before anything reads them, so their contents,
  NaN included, never change a result. The test fills them with NaN.

`step` is a parameter, not fixed at 32 bytes, so a cache may pad a feature's run or interleave heads.

One-row call over 350 positions, `hd` 128, cloud x86-64 core: 13.6-14.8 µs with `attend_f16` (after 2822), 10.9-12.3 µs
with `attend_f16_t`. What is left is mostly the scores' chain of fused multiply-adds (two chains, `hd` deep, a block).

## Rejected alternatives

- **Keep the layout and transpose faster.** 2822 did that; the work is still done per call and per row group, and a
  decode step reads each block once per call.
- **A flag on `attend_f16` for the layout.** A boolean argument changes what every other argument means; a second
  name keeps each call readable on its own (ADR 0076's first criterion).
- **Values feature by feature, keys by feature.** The output pass fuses position by position, eight features a register;
  values by feature would need the transpose this removes.
- **A fixed `step` of 32.** Cheaper to check, but it fixes the cache's layout for every program; the kernels take a
  register stride at no cost.
