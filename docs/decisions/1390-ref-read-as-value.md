# 1390. A `ref T` is accepted where a `T` is expected

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, ADR 0076); the designer left the call to the AI on 2026-11-30 (issue #1833)
- **Topic:** 7 — Ownership
- **Spec rules:** [own.ref.8](../spec/07-ownership.md)
- **Builds on:** [ADR 0063](0063-use-site-ref.md), [ADR 0067](0067-ref-access.md), [ADR 0193](0193-ref-cell-exclusivity.md)

## Context

Field access and method calls apply to the value inside a `ref T` with no
dereference (own.ref.3), but a `ref T` could not be passed where a plain `T`
parameter is expected: `show(r)` for `fn show(c Cfg)` was a type error. Code
that holds its objects in refs (the Garlic browser's script engine) needed a
`ref` twin of every helper, or a hand-written copy of the contents at each
call (`Cfg(n: r.n, ...)`), and the copies are the cost reported in #1746 and
#1831.

## Decision

1. A value of type `ref T` is accepted where a value of type `T` is expected
   by a declaration: an argument, a returned value, a field or list element
   being built, an assignment or a typed binding. `T` is one of the types a
   `ref` can hold (a number, `bool`, `char`, `str`, `bytes`, a struct, list,
   map or set).
2. It is an **implicit read of the cell**, with value semantics. The cell's
   contents at that point are the value, independent of the cell afterwards
   (own.val.1). The cell is checked as for any use through a `ref`
   (own.ref.7). A number or text is loaded; a struct, list, map or set is
   copied, as a read from any other place would be.
3. Writing through a `ref` stays explicit (`r.x = 1`, a `mut self` method on
   `r`). Nothing about `mut` changes.
4. The other direction is unchanged: a `T` where `ref T` is expected is an
   error, because it would silently make a new cell (own.ref.5), and the
   program's sharing would not be the one written. The message says to write
   `ref e`.
5. Operators are not included: `r + 1` for a `ref int` stays a type error;
   the rule is about where a declared type is expected.

## Why

AI understanding first: the reading of `show(r)` is local and has one
meaning, "pass what is in `r` now"; there is no borrow whose lifetime a
reader has to track, and a reader cannot be surprised by a later change
through another copy of the reference. A read-only borrow (the wording of
the issue) would show later writes made through other copies to the callee
only if nothing intervenes; that depends on analysis, so the rule fixes the
meaning as the copy and lets the compiler remove the copy where it can prove
nothing changes it (the work of #1831).

Speed: the copy is the cost of the explicit read the caller wrote before, or
less.

## Rejected alternatives

- **A read-only borrow with no copy.** Its meaning would depend on whether
  another copy of the reference is written during the call (own.ref.4), which
  a reader and an agent cannot see locally.
- **Accepting `T` where `ref T` is expected.** It hides the creation of a new
  cell, the one thing a `ref` argument is for.
- **Implicit reads in operators and conditions.** Wider than the issue, and
  the first uses are all calls; it can follow if needed.
