# 1416. A last-use list argument is handed to a function that only copies it

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, ADR 0076), requested by the designer through the coordinator
- **Topic:** 23 — Compiler architecture
- **Rules:** none new. It changes no behaviour, only which copies are made; it relies on `own.val.1` (values are independent) and `type.coll.4`
- **Issue:** #1882 (item 3, a value parameter stored into a struct field is copied on its last use)

## Context

A parameter without `mut` shares the caller's object, so `fn mk(xs List[int]) W` returning
`W(xs: xs)` copies `xs`: the caller may still read it (`own.val.1`). When the caller built the list
for the call (`mk(build(n))`, `mk([1, 2, 3])`) and reads it no more, that copy is a whole
list copied for nothing, and it is paid on every call in hot constructors.

## Decision

A MIR pass `compiler/mir/ownarg.ail`, run first in `inline_module`:

- A parameter qualifies when its only use in the callee is the first operand of `rt.list_copy`
  or `rt.list_copy_deep`. The callee gets a second body `NAME$own<k>` where that copy is the
  value itself.
- A call uses it only when argument `k` is a list defined in the call's block by `rt.list_new*`
  or by a call to a user function returning a list (a return is owned, `own.val.1`), every
  other use is a `push` or `reserve` onto it earlier in that block, and the call reads it once.
- Variables, fields, parameters, block parameters, `mut` arguments and anything used again keep
  the copy. Only `List` parameters; the original bodies are untouched and an unused second
  body is dropped.
- `AIL_OPT_OFF=ownarg` turns the pass off.

Measured on a cloud Linux container: 20000 calls of `mk(build(1000), r)` took 0.042 to
0.048 s before and 0.020 s after; building `compiler/main.ail` and the perfbench programs are
unchanged within noise.

## Rejected alternatives

- **An ownership flag on every by-value parameter:** a larger ABI change on both targets, for
  copies that only a few call sites can skip.
- **Moving on the caller's last use of a variable:** needs liveness across blocks and loops; the
  fresh-argument case is where the cost is and is provable inside one block.
- **Struct, map and set parameters in the same pass:** their copies are generated per type
  (`copy.T`, flat copies) and the fresh-value test differs; left for a later change.
