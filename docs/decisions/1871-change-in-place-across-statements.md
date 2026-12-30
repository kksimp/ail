# 1871. A field taken out, changed and stored back is changed in place whatever stands in between, when that can't see it

- **Status:** Accepted
- **Date:** 2026-12-29
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)), requested by the designer through the coordinator
- **Topic:** 23 — Compiler architecture
- **Rules:** own.val.1, own.val.2 (unchanged); tool.perf.7, tool.perf.8 (amended)
- **Builds on:** [ADR 1744](1744-hidden-copy-report.md), [ADR 1779](1779-copy-notes-before-inlining.md)

## Context

```ail fragment
mut other := self.device
other.draw(scene)
self.device = other
```

`other` is a copy by the language's rules, and the compiler leaves the copy out when nothing can tell
(`compiler/mir/lower_back.ail`). For that it reads every statement between the binding and the store-back, and it knew
few kinds: plain calls of the program's own functions, methods of locals, operators, `if` and loops. Any other statement
brought the copy back without a word. Two clock readings around `other.draw` made each frame of a game about 3 ms slower,
because the whole graphics device was copied: `time.mono_ns()` is a call through a module's name, and a name that is no
local was refused.

## Decision

**1. The question is only whether the statement can see the field or leave the block.** These no longer bring the copy
back: names that belong to no value of the function (a constant, a module, a type, an enum case, and calls through
them), fields of `self` read by their bare name when they are other fields, `else` with a value or a handler that stays,
`if` with a binding, `if` and `match` as statements or values, `break` and `continue` of a loop that is itself in
between, a tuple taken apart, map and set literals, `List[int]()`, and comprehensions.

A module-level value is a constant and can't hold a `ref` (own.ref.5), so nothing reached through such a name leads to
the field. What a call is given is still looked at argument by argument.

**2. These still copy**, because the field must keep its old value: `return`, `?`, an `else` that leaves, `break` or
`continue` of a loop around the block, a read of the field itself, a call of a method of `self`, and `self` as an
argument. `defer`, `unsafe`, `with`, `select` and function literals also still copy; in the programs looked at (std and
six applications) none of them stood in such a place.

**3. The copy report names the line.** `ail build --copies` and `ail perf --explain` listed such a copy already. When the
value is stored back behind it they now say which line keeps the copy, and the advice is to move that line in front of
the binding or behind the store-back.

**4. The report no longer loses copies.** It said "no copies" for a function that was put inline at every call, because
no function was left to report it; for a list whose object a later pass had taken apart (`rt.list_copy_data`); and where
a loop had been given a second version. All three are listed now, under the function they were written in.

## Rejected alternatives

- **A warning by default.** The program is right, and where the line has to be there the warning has no answer. The report
  is asked for by who looks for time.
- **A mark in the source that demands a change in place.** New syntax for what the compiler can find out.
- **Leaving with `return` or `?` by undoing the change.** It needs the old value, which is the copy.

## Consequences

Times for a struct with 200 lists, taken out of a field, changed by one addition and stored back, on the cloud x86-64
machine, in ns for each round:

| Between the binding and the store-back | Before | After |
|---|---:|---:|
| nothing else, or a plain call | 0 | 0 |
| `time.mono_ns()` | 2,188 | 42 |
| a constant | 1,805 | 0 |
| an enum case, a type's function | 1,802 to 2,045 | 0 to 4 |
| `else` with a value or a handler | 1,823 to 2,104 | 0 |
| `if` with a binding, `match`, `if` as a value | 1,804 to 1,961 | 0 to 2 |
| a loop with `break` or `continue` | 1,806 to 1,811 | 0 |
| a tuple, a map literal, `List[int]()`, a comprehension | 1,935 to 2,063 | 0 to 122 |
| `unsafe`, a function literal | 1,820 to 1,872 | the same |

What is left is the statement's own work (a clock reading is about 40 ns). The optimizer folds the additions of the
rounds that show 0.

Tests: `tests/native/run/take_back_statements.ail`, whose results are those of the compiler that copied.
