# 1383. A comprehension of zeros is one zeroed allocation

- **Status:** Accepted
- **Date:** 2026-11-29
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 23 Native code generation
- **Spec rules:** [expr.comp.1](../spec/05-expressions.md) (no change: the list is the same)

## Context

Compressors and table-driven code allocate zeroed scratch lists per block: hash heads, chain tables, frequency counts,
output buffers. The idiom `[0.to_u8() for _ in 0..n]` was lowered as a push loop that stored the length every step,
about 0.7 ns a byte on x86-64; the fill-loop pass (ADR 0816) does not see it, since each push writes the length to memory.
The heap already hands out zeroed blocks cheaply (fresh pages are zero, `alloc_z`).

## Decision

A list comprehension with one clause `for _ in 0..n` (no `if`, not `par`, not unpacking) whose element is a zero literal
(`0`, `0.0`, `false`, `0.to_u8()` and the other sized zeros, `0.to_f32()`) lowers to one call, `rt.list_zeroed(n, size)`
(`mir/lower_zeroed.ail`, `rt/native/list_zeroed.ail`): a list of `max(n, 0)` elements in a zeroed block of the
never-scanned kind (`mem.gc.5`), since none of these elements is a reference. The list is equal to the one the loop
makes, so no rule changes, and later pushes grow it as any list.

Measured on Linux x86-64 (cloud container), 200 lists of 1 MiB elements: `u8` 0.148 s to 0.021 s, `u32` 0.189 s to
0.032 s, `int` 0.170 s to 0.065 s.

## Rejected alternatives

- A constructor such as `List.zeros(n)` or `List[u8].filled(n, x)`: new vocabulary for what the comprehension already
  says; every reader and agent already writes the comprehension. A fill of any constant can follow the same path.
- Teaching the fill-loop pass to see the push loop: more general, but it has to prove the length store dead across the
  loop; the comprehension's shape is known when it is lowered, so the direct path is simpler and cannot misfire.
- Non-zero constants in this change: they need a fill after the allocation (`rt.fill`); left for when a user needs it.
