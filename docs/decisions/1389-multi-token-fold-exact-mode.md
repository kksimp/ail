# 1389. `rows_u4i8`: the assembled fold for every token count and for the three plane (exact) form

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer made ail-llm speed top priority (kksimp/ail#1799)
- **Topic:** 04 — Types
- **Spec rules:** none new; [type.bytes.32](../spec/04-types.md) gives the same floats as before (the expressions and their order are unchanged)
- **Relates to:** [ADR 1346](1346-rows-fold-kernels.md), [ADR 1343](1343-fold-planes.md), [ADR 1347](1347-dot-product-one-token-kernels.md)

## Context

ail-llm's issue 1799 measures that a pass of several tokens costs more in steps each time the kernel gets faster, because the fold stays
in AIL. `rows_u4i8` (ADR 1346) already folds in the runtime, but only one token (assembled, two rows at a time) and, for one plane
(`cx` given), the first `4 * (k / 4)` tokens (`rt.vec_fold_mlxk`). The exact form (three digit planes a token, `cx` empty) with two
or more tokens and the `k % 4` remaining tokens of the one plane form ran in scalar AIL. Measured on x86-64 (one thread, 2,048 rows
of 768 bytes, groups of 32, exact form, `tools/perfbench/micro/rows_fold3.ail`): the fold took 478 us at 2 tokens and 1,098 us at 5
tokens against kernels of 574 and 802 us, so at 5 tokens the fold was more than half of the call.

## Decision

- **Every `k >= 2` goes through `rt.vec_fold_mlxk`**, `4 * ceil(k / 4)` lanes: the token lists `sx`, `cx`, `xs` are copied once per
  call with zero pad lanes to a multiple of four tokens, the kernel writes four lanes a row into a scratch list, and the `k` real
  lanes of each row are copied to the result. The pad lanes read sums that lie inside the kernel's output (`kp <= tw`) and their results are
  dropped. For `k % 4 == 0` and one plane nothing is copied and the kernel writes the result directly, as before.
- **The exact form first joins its planes into one lane a token** (`s0 + 256 * s1 + 65536 * s2`, wrapping, in place, token `j` from
  lanes `3j..3j+2` to lane `j`, safe in ascending order), then runs the kernel with `cx` 0, which selects the term
  `(s * sx) * v + z * xs` (`s * sx * v` in the order the spec gives it: a different rounding than the one plane term, so a second
  term in both kernels, chosen by the `cx` word). Every multiply and add is still its own `vmulpd`/`vaddpd` (`fmul`/`fadd`), so a token
  in a pass has the bits it has alone.
- One token keeps its own assembled fold (`rt.vec_fold_mlx`, two rows at a time); the Q4_0, Q8_0 and Q4_K folds are unchanged.

## Rejected alternatives

- **A separate kernel for the three plane form.** One kernel with a mode word is less code to keep identical on two targets.
- **Reading past the end of the token lists for the pad lanes.** Works in practice but reads outside the object; the copy is a few
  hundred bytes a call.

## Measurements

x86-64 cloud Xeon, one thread, `rows_fold3.ail`, us a call, whole call before and after (shared box, noisy): 2 tokens 1,053 to 636, 3
tokens 1,210 to 876, 5 tokens 1,901 to 994; the fold alone at 5 tokens 1,098 to 519. Exactness against the reference loop in
`tests/native/run/bytes_rows.ail`, which now has exact forms of 2, 3, 4 and 5 tokens and one plane forms of 2 and 6 tokens, on x86-64
and under qemu aarch64 (default and `-cpu cortex-a76`). M2 timings: the pull request.

## Not done

Lane padding in the kernel (three exact tokens are nine lanes and run as sixteen), the lane kernels of `block_q8_0` and `block_q4_0`
(issue 1799 item 3), `block_u8i8` (item 4) and the interval mode (item 5): each its own change.

## Amendment 2026-11-30: the join as a kernel, the fold split by mode

- `rt.vec_join3` (compiler/x64/kernels_fold.ail, compiler/a64/kernels_fold.ail; the AIL body in rows.ail is its definition) does the
  plane join in place for a chunk of rows in one call, replacing the AIL loop. x86-64 is scalar, about nine instructions a token and
  group. A two-token vector join there (three loads, `vpshufd`, three `vpblendd`, shifts, adds, one store) was built, was exact and
  measured no different (fold 420 to 424 us at 5 tokens), so the join is not what is left of the fold on x86-64; it was dropped. ARM64 uses
  `ld3` (two tokens a pass, `Asm.lld3_2d`), not yet timed on the M2.
- The fold kernel's group loop is emitted twice (one plane, three planes), chosen once a row, so no mode test remains in the loop.
- Measured on x86-64 (same shape, best of runs, shared box): the fold alone 309 to 250 us at 2 tokens, 360 to 290 at 3, 385 to 300 at
  4, 524 to 439 at 5; the whole call at 5 tokens 996 to 896 us. The kernel is 470 us there, so the fold is still 45% of the call.
- **Lanes a call runs.** The kernels take 4, 8 or 16 lanes, so 3 exact tokens (9 lanes) and 4 exact tokens (12 lanes) run as 16: kernel
  470 us against 317 at 2 tokens (6 lanes, run as 8). A 12-lane block needs every multi-token kernel (Q4_0, Q8_0 and the K formats, the
  `_dp` and `_dz` forms, `block_i8`'s layout) to take `tw` 12; not done. Draft sizes of 2 and 5 exact tokens (8 and 16 lanes) lose nothing.

**For callers (draft sizes).** The kernels run 4, 8 or 16 lanes, so in the exact form 2 tokens (6 lanes, run as 8) and 5 tokens (15
lanes, as 16) lose nothing to padding, 1 token is the one-token path, and 3 and 4 tokens (9 and 12 lanes, both run as 16) pay for lanes
they do not use: kernel 470 us against 317 at 2 tokens (x86-64, 2,048 rows). In the one plane form 4 and 8 tokens fill their lanes.
