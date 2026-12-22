# 1662. Float functions that write no memory do not stop a loop's reads from moving out

- **Status:** Accepted
- **Date:** 2026-12-22
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** Native backend
- **Spec rules:** native.fwd.4, native.bce.1, native.bce.20, native.vec.7 ([23-native.md](../spec/23-native.md))
- **Amends:** [ADR 1142](1142-element-wise-vector-loops-and-list-alias-classes.md), [ADR 1320](1320-struct-field-list-loads-hoisted.md), [ADR 1330](1330-vector-exp-and-vector-registers.md)

## Context

kksimp/ail#2882: `b.g[i] = f(b.g[i], b.u[i])` with an `f32` `exp` in `f` takes about 25 times as long when `b` is a
`ref` as when `g` and `u` are lists. The `ref` form reads each list's header, and tests the cell's busy mark
(own.ref.7), on every pass, and the vector loops need both out of the loop. The passes that move them out (licm.ail,
hoist.ail, and the guard of bce.ail) give up on a loop with any call, since a call may write any memory. `x.exp()`
is a call to a runtime function until the vector loop replaces it. The scalar `f32` `exp` is a long chain of single
operations, so staying scalar costs the full width of the lanes.

A second list field had one more obstacle: a list header kept in place (mem.layout.7) is read at the object's address
plus a constant, and only copies moved out of the loop, not that addition.

## Decision

`quiet_call` (`compiler/mir/quietcall.ail`) names the runtime calls that are functions of their numbers alone: those the
vector loops compute on lanes, `exp` of a `float` and of an `f32`, `tanh`, `ln`, `max` and `min`. The three passes treat
them as arithmetic. `licm_copies` also moves the address of a field kept in place, an object's address plus a constant,
out of the loop. `AIL_OPT_OFF=quietcall` turns the first part off.

## Rejected alternatives

- **Marking every pure runtime function:** no loop on lanes gains from the others, and each name is a promise that has to
  hold when its body changes.
- **Inlining the scalar `exp` before the passes:** the vector loop recognises the call, and would have to recognise its
  body instead.
- **Asking programs to take the lists out of the cell first:** the slow form is the natural one, and nothing tells its
  writer that it is slow.
