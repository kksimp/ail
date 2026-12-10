# 1515. `with` changes a mutex's value in place; a trap inside it poisons the mutex

- **Status:** Accepted
- **Date:** 2026-12-04
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the coordinator chose option B; issue #2275; not syntax
- **Topic:** 11 Concurrency
- **Spec rules:** [conc.share.5, conc.share.6](../spec/11-concurrency.md)
- **Amends:** [ADR 0301](0301-with-mutex-block.md) (a trap no longer restores the old value), [ADR 0189](0189-mutex-access-form.md) (`get` holds the lock while it copies)

## Context

`m.get()` and `with m as mut x` copied the whole value (ADR 0189, ADR 0301),
so each access to a `Mutex[Map[K, V]]` cost O(entries): 60 µs per lookup and
46 µs per update at 10,000 entries (Linux x86-64). A server's shared tables
(Allium's rate limits, caches, sessions; `std.net.web.MemoryStore`) are
exactly that shape. The copy in `with` existed only so that a trap inside the
block could leave the old value (ADR 0301: "all or nothing").

## Options considered

### Option A — keep the copy in `with`
- **Pros:** no rule change.
- **Cons:** every update stays O(n); servers shard maps into tiny pieces to cope.

### Option B — in place; a trap inside the block poisons the mutex (chosen)
- **Pros:** O(1) updates. Nobody ever reads a half-written value, so the
  block is still all or nothing as far as any other task can tell. The trap
  message names the block and the fix.
- **Cons:** after such a trap the value is lost until `m.set(v)`; a program
  that went on reading the old value now traps.

### Option C — in place; a trap leaves the partial writes
- **Pros:** never traps later.
- **Cons:** other tasks silently read a half-done update (a map with one of
  two related keys written): the failure AI understanding rules out first.

## Decision

`with m as mut x` binds `x` to the value `m` holds and the block changes it in
place; the value of `x` is stored when the block ends. If a task traps inside
the block, the lock is released and `m` is poisoned: every later `get`,
`swap`, `lock` and `with` on it traps (`conc.share.6`) with a message naming
the block and saying that `m.set(v)` gives it a known value again. `set`
clears the poison. A value from `lock` is still a copy, so a task that ends
holding it leaves the value as it was.

`m.get()` holds the lock while it copies, since a `with` may be changing the
value. A read-only call through it (`m.get().get(k)`, `.contains(k)`,
`.len()`, `.is_empty()`, `.first()`, `.last()`, `.keys()`, `.values()`, and
`m.get().get(k) else d`) reads the value in place under the lock and copies
only its result, when its arguments make no call and can't leave early.

## Rationale

AI understanding (criterion 1) rules out C. Between A and B, B keeps the
property ADR 0301 wanted (no task sees half an update) and turns an O(n)
cost on every access into O(1) (speed, criterion 3), at the price of a
recoverable trap after a bug. 10,000 entries, Linux x86-64: lookup 60 µs to
66 ns.

## Consequences

- conc.share.5 and conc.share.6 are amended in place; no new trap kind (the
  poisoned access traps as conc.share.6).
- The mutex record grows by two words (state and the message).
- A long-running server recovers from a poisoned table with `m.set(...)`.

## Rejected alternatives

- A: O(n) per update.
- C: a silent half-written value.
- Copy-on-write snapshots for `get`: a reference count on every value for one case.
- A new `m.reset(v)`: `set` already replaces the value; one way is enough.

## Amendment 2026-12-10: a read-only binding of `m.get()` reads in place (#2428)

*Decided by: AI (delegated, ADR 0076); not syntax; no rule changes.*

A server keeps its configuration in a `Mutex` and each connection task binds
it once, `live := sh.live.get()` (Allium), so every connection copied the whole
plan. kksimp/ail#2428 asked for shared read-only data; this needs no new type
or syntax.

`x := p.get()` without `mut`, where the place `p` is a `Mutex[T]` whose value a
binding would copy, binds `x` to the value the mutex holds (`lend_let`,
`rt.mutex_lend`). The value can't change under `x`: `set`, `swap` and `unlock`
store a new object, and `with`, the only change in place, now copies the value
first when a binding has read it (`M_LENT`, one bit of the mutex's state;
`rt.mutex_lent`). `x` is borrowed like a parameter, so returning, storing,
sending or `mut`-binding it copies, and no later copy of it is turned into a
move (own.val.1, conc.share.1). When the task itself holds the mutex (`lock`,
`with`), the binding copies as before. Values are as independent as they were;
only the copy moves from every read to the first `with` after a read.

Rejected: a new `Frozen[T]` or `Shared[T]` type (a second way to share a value,
and programs written with `Mutex` keep paying); copy-on-write with a reference
count (a count update on every share, rejected above); lending to `mut`
bindings (the binding itself would change the mutex's value).
