# 1547. `w.matmul_q`: vector dequantising kernels and 16 rows a vector for few columns

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-07
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); kksimp/ail#2214 (the speed left after ADR 1498)
- **Topic:** 17 — Standard library
- **Spec rules:** none new; std.tensor.28 amended (how rows are dequantised; results unchanged)
- **Relates to:** [ADR 1498](1498-tensor-matmul-quantized-rows.md), [ADR 1328](1328-tensor-f32-matmul-register-blocked.md), [ADR 0008](0008-isa-priority-policy.md)

## Context

ADR 1498 dequantised each weight row in AIL, one `float` at a time into a wide buffer, narrowed it, and called `vec_mm32b`
for that one row. On a 1,536 by 1,536 matrix the dequantising took 3 to 5 ns a weight, ten times the product itself, and the
one-row product kept only one sum chain busy per column. #2214 asked for the weights to be dequantised straight into the
product's registers.

## Decision

- **Kernels.** `rt.vec_dq4k`, `rt.vec_dq6k` and `rt.vec_dq80` (rt/native/tensor_q.ail, whose AIL bodies are the definitions)
  turn `nb` blocks into consecutive `f32` weights. x86-64 (`compiler/x64/kernels_dq.ail`, AVX2) does eight digits a step,
  ARM64 (`compiler/a64/kernels_dq.ail`, NEON) sixteen: digits widened to 32-bit lanes, converted exactly, then the same
  rounded `f32` multiply (and, for Q4_K, subtract) as the definition, so the weights are the same bits.
- **More than 8 columns.** Four rows are dequantised side by side and multiplied by `vec_mm32b`'s four-row form.
- **8 or fewer columns, 16 or more rows.** Sixteen rows are dequantised, transposed (`rt.vec_tr16`, a bit copy) into a
  `k` by 16 operand, and multiplied as `x` transposed times it. Element `(j, r)` adds `x(p, j) * w(r, p)` in order of `p`
  from zero: the same products and sums, with 16 rows' chains in one vector. Leftover rows take the four-row form.

The order and rounding of std.tensor.7 are unchanged, so results are the same bits as before on every target
(tests/native/run/tensor_matmul_q_wide.ail checks against the rule written out, under qemu for ARM64 too).

Measured on a cloud x86-64 host (one thread, 1,536 by 1,536, median of runs), before and after:

| Kind | 1 column | 16 columns | 64 columns |
|---|---|---|---|
| Q4_K | 7.5 to 0.9 ms | 5.7 to 1.8 ms | 17.7 to 6.5 ms |
| Q6_K | 7.1 to 0.9 ms | 6.8 to 1.9 ms | 18.6 to 6.1 ms |
| Q8_0 | 12.8 to 0.8 ms | 12.4 to 1.6 ms | 24.2 to 5.2 ms |

With many columns the time is now `vec_mm32b`'s. ARM64 timing waits for the Mac.

## Rejected alternatives

- **Dequantising inside the product loop (one broadcast weight a step).** The product walks the columns in blocks of 16
  with the whole `p` loop inside each block, so every block would dequantise the row again: `n / 16` times the work for
  wide `x`, and a new product kernel per kind and target.
- **Splitting rows across the thread pool, as `a.matmul(b)` does.** ADR 1498 leaves threading to the caller (ail-llm
  splits rows itself); changing that is a separate decision.
- **The transposed form for every column count.** From about 12 columns the four-row form fills its vectors and needs
  no transpose; 8 is where the two measured even.
