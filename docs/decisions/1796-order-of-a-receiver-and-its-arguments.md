# 1796. A receiver that is only read is read before the arguments

- **Status:** Accepted
- **Date:** 2026-12-25
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 06 — Mutability and ownership
- **Rules:** own.val.1 (one paragraph more), type.coll.4
- **Builds on:** [ADR 0060](0060-mutable-value-semantics.md), [ADR 0756](0756-bytecode-differential-fuzzing.md) ("a receiver is evaluated before its arguments")

## Context

An argument may change what the call is made on: `c.total(cut(c))` where `cut` shortens a list that `c`, a `ref`, holds.
The spec did not say which value the call sees. Functions a program writes already saw the receiver as it was before the
arguments, but built-in methods and slices each did what their code happened to do.

## Decision

- A method that only reads its receiver sees the value it had before the arguments were worked out, as `==` and the
  other operators see their left side.
- A method that changes its receiver (`mut self`) reaches it after its arguments.
- An index or a slice is a place. It is reached after its index or its ends, so one that is then too short traps with
  type.coll.4.

No new syntax. A program whose arguments change nothing that the call reads is not affected.

## Alternatives

- **Everything is reached after the arguments:** then `x.f(g())` and `f(x, g())` differ, and so do `a == g()` and `a.eq(g())`.
- **A copy of the receiver for every call:** right too, but a list would be shared, and so copied at its next write, for
  calls whose arguments change nothing. The compiler holds the value only when an argument can change it.
- **Refuse such expressions:** the checker can't see every write through a `ref`, and most of them read well.
