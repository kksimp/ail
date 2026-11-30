# 1398. `std.once`: process-wide constants readable inside `par`

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, ADR 0076), requested by the designer through the coordinator
- **Topic:** 11 — Concurrency
- **Rule:** `conc.par.25`; issue #1801 (item 3)

## Context

ail-llm times its kernels at load and picks the fastest. The choice has to reach a `par`
body, which must have no effect (`conc.par.2`). Today the choice is a field of every struct
that reaches the loop. A module constant cannot hold it: constants are computed at compile
time and may call no function with a capability (`ct.const.2`), and a mutable top-level
variable is an error (`mod.const.1`). Every `task.*` call is refused in a `par` body
(`conc.par.2` (3)).

## Decision

A standard module `std.once` with two functions on `int` values keyed by a name:

- `once.set(name, v)` has the `io` effect, so no `par` body can call it. The first set of a
  name publishes the value; the same value again does nothing; another value traps
  (`conc.par.25`).
- `once.get(name)` has no effect and returns the value; an unset name traps.

The table is 64 entries in a page of its own, made on first use, and holds the name (up to
40 bytes) beside the value, so there is no hash collision to reason about. `set` runs under
the allocation lock, and publishes the entry with an atomic store after the value, so a
reader on another thread sees the whole entry or none.

## Why

- **`get` is a read of state that does not change while a region runs.** The loop's result
  stays the same on every run as long as the constants are set before it starts, so
  `conc.par.1` holds. A constant set while a region is running is not visible to it, and
  the spec says so.
- **`int` only.** A kernel choice, a block size or a flag is an `int` or fits one. A float
  or a string would need the collector to know the table.
- **Not a mutable global.** `set` is once per name and a different value traps, so the
  value read inside a loop is never one that changes under it.

## Rejected alternatives

- A top-level `mut` or a `static`: refused by `mod.const.1` and it would make every
  function that reads it impure.
- Allowing `task.get_const` in `par` bodies: every `task.*` call is refused there because the
  rest wait on other tasks.
- A computed module constant (`K := pick()`): `ct.const.2` needs compile-time evaluation
  without capabilities, and timing needs the clock.
- A hash of the name as the key: a collision would silently alias two constants.
