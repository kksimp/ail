# 1360. A slice bound to a local is read in place when its only uses are `len` and kernel operands

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-11-29
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer made ail-llm speed top priority (kksimp/ail#1727)
- **Topic:** 23 — Native
- **Spec rules:** [type.bytes.4](../spec/04-types.md), [type.coll.4](../spec/04-types.md)
- **Relates to:** [ADR 1333](1333-bytes-block-nibble-product.md), [ADR 1346](1346-rows-fold-kernels.md)

## Context

The block and dot kernels read a slice of a variable in place only when it is written in the call (`out.block_u4i8(d[a..b], ...)`,
`Lower.bdot_operand`). With `w := d[a..b]` the slice is a value and `rt.bytes_slice` copies it. In ail-llm's prefill that
made `rows_u4i8` 5 times slower (17 s to 96 s for 512 tokens: the weights are 100+ MB and the call runs hundreds of thousands of
times); the source gives no hint.

## Decision

- **A MIR pass, `compiler/mir/sliceview.ail`, before the loop passes.** A `rt.bytes_slice` or `rt.list_slice` is dropped when every use of
  its value is a `len` (it becomes `end - a`) or the list operand of a kernel that takes a `(list, from)` pair, with `from` the
  constant 0 (the pair becomes `(d, a)`). The kernels: `rt.bblock_u4i8`, `rt.bmq_run`, `rt.rows_q`, `rt.rows_u4i8`, `rt.bytes_dot`,
  `rt.bytes_dot4`, `rt.list_dot`, `rt.list_dot_f16`. Any other use (a block parameter, a copy, a call that wants the value) keeps the copy.
- **The bounds check stays where the slice is bound**, so the trap site and message are unchanged; only the copy goes.
- **`bytes` are immutable**, so the pass applies to any block structure. **A list can change under the window**, so a list slice is
  read in place only when nothing on any path from the slice to a use (the path that does not take the slice again) can write
  memory: arithmetic, `len`, `get`, the checks and the reading calls themselves. A `set`, a `push` or any other call between the slice and
  a use keeps the copy.
- **Measured** (x86-64): 20000 calls of `block_u4i8` on a 900 KB slice bound to a local, 419 ms before, 2 ms after (the slice written in the call: 1 ms).
  200 calls of `x := xs[a..b]; x.dot(ys[a..b])` over 900000 floats, 206 ms before, 103 ms after (written inline: 100 ms). `x.sum()` on a slice
  is unchanged (it is not a kernel).
- **Reductions** (type.coll.12): a list slice whose uses are `len`, `sum` of `int`, `float` or `f32`, and `min` or `max` (and the `get` of the
  index they found) is read in place by range-taking variants, `rt.list_sum_int_r`, `rt.list_sum_float_r`, `rt.list_sum_f32_r` and
  `rt.list_extreme_r` (`(d, a, b)`; `min` and `max` return an index in `d`, or -1). They run the same loops as the originals over
  `a..b`: the same fixed summation tree, the same overflow trap text, the first least or greatest element. The pass lowers
  the runtime variants by name from the original call (`lower_rt`). The no-write rule is now per path: the blocks between the slice and
  a use, on any path that does not take the slice again, are checked, so a slice taken in each round of a loop is read in place. Other
  folds (`any`, `all`, `fold`, `count`) lower to index loops over the list; they are not rewritten (an index shifted by `a` would hide the
  induction variable from the loop passes), so they still copy. Measured: 100000 rounds of `x := xs[i % 64..i % 64 + 4000]; t += x.sum()`, 740 ms
  before, 590 ms after.
- `AIL_OPT_OFF=sliceview` turns the pass off. Tests: `tests/native/run/slice_view_reduce.ail`, `slice_view_reduce_trap.ail`, `tests/native/run/slice_view.ail`, `slice_view_trap.ail`, `slice_view_list.ail`.

## Rejected alternatives

- **A slice view type for `bytes` and lists.** Interior pointers for the collector and a new type everywhere; much larger than the cases that matter.
- **Forwarding in the lowering (AST scan of the local's uses).** A walker over every expression form and a hook in `lower.ail`; the MIR
  pass sees the same uses with one use count and needs no change to `lower.ail`.
- **Rewriting every `get` of a slice to `get(d, a + i)`.** The shifted index would hide the induction variable from the vectoriser and the bounds
  pass, which can make a loop over the window slower than over the copy.
- **Reading a list slice in place without the path check.** A write between could change what the slice must hold.
