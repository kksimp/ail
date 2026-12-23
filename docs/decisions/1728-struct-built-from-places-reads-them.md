# 1728. A struct built from places and only read shares their objects

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** native code, copies
- **Spec rules:** none new; own.val.1 and own.val.2 ([07-ownership.md](../spec/07-ownership.md))
- **Extends:** [ADR 0060](0060-mutable-value-semantics.md), [ADR 1416](1416-own-argument-bodies.md)

## Context

A frame loop builds a value for one call and drops it:

```text
scene := Scene(camera: cam, items: items, light: light)
draw(mut r, scene)?
```

`Scene(items: items)` copied `items`, with everything it holds, so that the two stay independent (own.val.1). In
the 3D world test that is the whole item list on every frame. Neither value changes while `scene` is read, so
the copy buys nothing. `x := place` without `mut` already reads its place in place on those terms
(`bind_let`, `note_let_rest`); a struct literal did not.

## Decision

`s := T(a: p, ...)` without `mut` shares the object of each argument `p` that is a place when

- `p` lies in a fixed binding, or in a local that holds its own object (or a `mut` parameter of a function whose
  parameters hold no shared object) that no statement changes from this one to the last that mentions `s`
  (a `defer` that mentions `s` counts to the end of the block); and
- `p` does not go through a `ref` or pointer, is not an optional's content, and is an object, not the address of
  a field kept in place in another struct.

`s` is then a binding that reads someone else's objects, as `x := place` read in place: it is not owned, so it is
copied whole wherever it is returned, stored, pushed, sent, captured or bound again, and the locals it reads from
may not give their objects away while it lives. Arguments that do not qualify are copied as before.

This is storage sharing under own.val.2: no program can tell. No rule is added, and own.val.3, kept for this,
is handed back.

`compiler/mir/lower_litlend.ail`; `AIL_OPT_OFF=litlend` turns it off.

## Consequences

- `tests/native/run/lit_lend.ail`: 3,000 frames over 2,000 items, 90 collections before and none after, with the
  same values; twelve sections change the source after, during and around the struct's reads.
- A list header kept in place in the new struct (mem.layout.7) is a second header for the same block. Neither
  is pushed to while both live, and the source's header keeps its block (`put_inline` gives it up only for a
  value nobody else holds).

## Alternatives

- **Take the argument over when it is not used again** (the first plan, `ownarg` for structs). The frame loop
  reads `items` again on the next pass, so its use is never the last; rejected as the main fix. It stays open
  for values built just for the call.
- **Copy on write.** Every store would test a mark, a cost on all code that users can't opt out of (ADR 0076,
  escalation rule 3). Rejected.
- **Share when the callee only reads its parameter**, without looking at the caller's block. The struct can be
  read after the call, so the caller's statements decide; rejected as unsound alone.
- **A `mut` struct too.** A change through it would show in the source. Rejected.
