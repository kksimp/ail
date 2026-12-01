# 1439. Attention kernels for `mix_f16` and `scores_f16`, and a longer prefetch in the fused rows kernels on x86-64

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-01
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer made ail-llm speed top priority (kksimp/ail#1964)
- **Topic:** 04 — Types
- **Spec rules:** none new; [type.bytes.38](../spec/04-types.md) gives the same bits as before
- **Relates to:** [ADR 1361](1361-decode-step-kernels.md), [ADR 1388](1388-weight-prefetch-one-token-kernels.md),
  [ADR 1437](1437-fused-rows-and-token-lanes.md)

## Context

After a long prompt, a decode step of ail-llm spends most of its attention time in `mix_f16` and `scores_f16` (M2, 800
positions: mix 59%, scores 34% of a layer's attention). Both made one `rt.vec_dot16h` call per value row or key, so the
per-call cost and the reduction tree of each call were paid once per 16 halves. Separately, the fused and lanes kernels of
ADR 1437 kept `PF_AHEAD` (4 K), the distance ADR 1388 timed for the one-token kernels.

## Decision

1. `out.mix_f16` with `vrow == 16` (the cache's 16-position blocks) runs each head's value rows in one `rt.vec_mix16h` call:
   x86-64 four rows a step (the last two levels of four rows at once, `vperm2f128` and `vhaddpd`), ARM64 two (`faddp v.2d`).
2. `sc.scores_f16`'s one-head path with `hd % 16 == 0` runs a head's keys through `rt.vec_dots16h`, two keys a step, the query
   read once for both.
3. Each row's products and additions are those of `rt.vec_dot16h`, operand order kept. Its partial sums start at `0.0 +
   product`, which only turns a product of -0.0 into +0.0; one `0.0 + sum` a row gives the same bits (argued in the kernel
   docs). The AIL bodies in compiler/rt/native/nn.ail are the definitions; other targets run them.
4. x86-64: the fused and lanes kernels (`rt.vec_rows4_*`, `rt.vec_rows4k_*`) prefetch `R4_PF` = 16 K ahead. A constant, not a
   build knob (the build cache ignores environment knobs, kksimp/ail#1965). ARM64 keeps no prefetch (ADR 1388). Measured on
   a 4-core x86-64 box: decode about 12% faster at one thread and 0 to 10% at four; a short prompt at one thread (the lanes
   kernel) 4 to 12% slower, prompts at four threads level. Decode is the common cost, so 16 K is kept for both kernels; a
   separate distance for the lanes kernel is left until a second x86-64 machine is timed.

## Rejected alternatives

- **Widen each key and value once for all query heads of a KV head (`rt.vec_keysh`, `rt.vec_mixh`).** Prototyped: equal or 1
  to 2% faster at short context, a tie at 800 positions on x86-64; not worth two more kernels until the M2 is timed.
- **Splitting attention by position and dimension ranges across the pool.** Same bits, but 8 to 15% slower at 800 positions on a
  4-core x86-64 box (three dispatches a layer).
- **16 K prefetch on ARM64.** On an M2 decode was 2 to 5% faster but prompts (lanes kernel) 17 to 20% slower.
- **A build-environment knob for the distance.** Ignored by the build cache (#1965), so a timed binary could silently be
  built with another distance.

## Consequences

The golden tests/native/run/nn_mix16.ail compares both kernels with `rt.vec_dot16h` in 685 cases, signed zeros included (a
kernel without the `0.0 + sum` fails 16, a reordered reduction 32 on x86-64 and 49 on ARM64 under qemu);
kernel_keeps_floats covers both. ARM64 speed of the two kernels is not yet timed (qemu checks bits only). Measurements are in
the pull request.
