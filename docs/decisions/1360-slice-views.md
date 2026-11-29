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
  read in place only when all its uses lie on one straight run of code from the slice (jumps, and branches whose other arm only
  traps, into blocks with no other way in) and nothing on that run can write memory: arithmetic, `len`, `get`, the checks and the
  `dot` calls themselves. A `set`, a `push` or any other call between the slice and a use keeps the copy.
- **Measured** (x86-64): 20000 calls of `block_u4i8` on a 900 KB slice bound to a local, 419 ms before, 2 ms after (the slice written in the call: 1 ms).
  200 calls of `x := xs[a..b]; x.dot(ys[a..b])` over 900000 floats, 206 ms before, 103 ms after (written inline: 100 ms). `x.sum()` on a slice
  is unchanged (it is not a kernel).
- `AIL_OPT_OFF=sliceview` turns the pass off. Tests: `tests/native/run/slice_view.ail`, `slice_view_trap.ail`, `slice_view_list.ail`.

## Rejected alternatives

- **A slice view type for `bytes` and lists.** Interior pointers for the collector and a new type everywhere; much larger than the cases that matter.
- **Forwarding in the lowering (AST scan of the local's uses).** A walker over every expression form and a hook in `lower.ail`; the MIR
  pass sees the same uses with one use count and needs no change to `lower.ail`.
- **Reading a list slice in place across any block.** A write in a block between could change what the slice must hold.
