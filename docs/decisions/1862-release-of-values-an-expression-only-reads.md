# 1862. A unique value that an expression makes and only reads is released after its statement

- **Status:** Accepted
- **Date:** 2026-12-26
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 7 — Ownership
- **Spec rules:** [own.uniq.7](../spec/07-ownership.md#unique-types-and-cleanup) (widened); own.uniq.3
- **Extends:** [ADR 0191](0191-cleanup-with-drop.md)

## Context

own.uniq.3 says a unique value's `drop` runs exactly once, when the scope that owns it ends. Some values had no owner: in
`file.open(path)?.size()` the file is made by one call and read by the next, and no name holds it. Its `drop` never ran, so
the file stayed open. The same held for `peek(make())`, `make().n`, `for r in all()`, `match make()` and a value in a text
or a condition. A value that waited for a call, a literal or a comprehension was lost too when a later part failed:
`Pair(a: open(p)?, b: open(q)?)` left `a` open when `q` was missing.

## Decision

- A unique value that an expression makes and nothing takes over belongs to its statement. It is released when the
  statement ends, the last one made first, and also when the statement leaves by `?`, `return` or `break`.
- One made in the condition of an `if`, a `while` or a match arm is released when the condition is worked out, before the
  body runs. One that a loop goes over is released after the loop. The value a `match` takes apart is released after the
  `match`, without the parts an arm moved out.
- A value on its way into a call, a literal or a comprehension belongs to the statement until the whole is built.
- What is read out of such a value and outlives it (`make().names`) is copied first when a `drop` may change it.

Native: each such value has a hidden variable and a flag, as a named unique value has (`compiler/mir/lower_uniqtemp.ail`).

## Rejected alternatives

- **Release right after the last read, inside the expression.** Shorter lives, but `make().items` would be read after its
  owner is gone, and the moment depends on how the compiler orders an expression. A statement is a boundary one can see.
- **Release at the end of the block.** One rule for named and unnamed values, but a loop's condition or a long function
  would keep files and locks open that no name can reach.
- **An error: a unique value must have a name.** Nothing hidden, but it refuses `file.open(p)?.size()`, which reads well
  and is in use, and costs a line for each.
- **Keep a condition's values until the `if` ends.** Then a lock taken only to test something would be held in the body.

## Consequences

- A `drop` now runs that did not run before. A program without such a value gets the same code: the compiler and 130
  programs of `tests/cases` are the same byte for byte. Where there is one, the cost is its `drop` and one flag.
- Building the compiler takes the same time (142.6 s against 138.8 s at best of three, 144.4 s against 143.7 s in the middle;
  runs differ by more than that).
- Not covered yet, as before: a trap inside a generator, and a trap in an arm that took a part out of its value, still leave
  that value's `drop` out.
- Tests: `tests/cases/unique_read_once.ail`, `unique_half_built.ail`, `unique_loop_made.ail`.
