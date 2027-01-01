# 1796. Arguments, and the receiver of a built-in method, are read in turn

- **Status:** Accepted
- **Date:** 2026-12-25
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** Ownership; Native backend
- **Spec rules:** expr.call.3, own.val.1, type.coll.4
- **Builds on:** [ADR 0060](0060-mutable-value-semantics.md), [ADR 0454](0454-named-arguments.md)

## Context

A later argument of a call may change the place an earlier one was read from: `f(xs, grow(mut xs))`. Arguments are
evaluated in order (expr.call.3) and a parameter without `mut` is an independent value (own.val.1), so `f` must get `xs`
from before `grow`. The native compiler passed the list itself, and `f` saw it after `grow`.

The spec said nothing of the value a method is called on: `c.xs.concat([c.restart()])`, where `restart` replaces `c.xs`.
The compiler took the list's address or length first and read the elements after the arguments had run, so a method could
see a mix of the old and the new list.

## Decision

- An argument without `mut` keeps the value it had when its turn came.
- A built-in method that only reads what it is called on reads it first, then each argument in turn, as `==` and `+` read
  their left side first.
- A method that changes what it is called on reaches it after its arguments, as an assignment reaches its place after the
  right-hand side: `c.xs.push(c.restart())` pushes onto the list `restart` left.
- A method of the program's own type reaches `self` after its arguments, as before, also when `self` lies in a `ref` cell
  (tests/cases/method_receiver_ref.ail).
- An index or a slice is a place, reached after its index or ends. When they shorten the list, the bounds are checked
  against the shorter list (type.coll.4).
- That holds at every level of a place: in `c.a.rows[f(c)][g(c)] = v` both indexes are evaluated, then `v`, then the
  place is reached. Each index is evaluated once (tests/cases/place_after_index.ail).
- A `mut` argument is the place itself: its indexes are evaluated once, in its turn, and it is reached after the
  arguments that follow it, so nothing they change there is lost (tests/cases/mut_arg_place.ail).
- `xs.get(i) else d` reads in the same order as `xs.get(i)`.
- The compiler copies a value only where a later argument can write it while it is still in use; every other call is
  compiled as before.

## What a program sees

Only a call with an argument that changes what an earlier part of the same call reads differs:

```ail
struct Counter
    xs List[int]

fn Counter.restart(mut self) int
    self.xs = [0]
    9

fn both(xs List[int], n int) str
    "{xs} {n}"

fn main()
    mut c := Counter(xs: [1, 2, 3])
    print(c.xs.concat([c.restart()]))    # before: [0, 9]   now: [1, 2, 3, 9]
    c.xs = [1, 2, 3]
    print(both(c.xs, c.restart()))       # before: [0] 9    now: [1, 2, 3] 9
```

A program that wants the list as the argument leaves it runs the argument first:

```ail
struct Counter
    xs List[int]

fn Counter.restart(mut self) int
    self.xs = [0]
    9

fn main()
    mut c := Counter(xs: [1, 2, 3])
    n := c.restart()
    print(c.xs.concat([n]))              # [0, 9], before and now
```

A slice whose end shortens its own list, such as `xs[0..cut(mut xs)]`, now traps with type.coll.4. Before, it gave a
slice of the longer list.

## Cost

The rule for arguments adds no copy in any of 41 programs (the AIL apps and their tools) nor in the compiler. A loop of
`dot` calls over rows runs the same number of instructions (within 0.03%). Of the 39 programs of the suite `counts`, one has
one more copy: `std.regex` copies a short list once for each `regex.compile`.

## Rejected alternatives

- **Every built-in method after its arguments.** `a.concat(f())` and `a + f()` would then disagree.
- **Every method before its arguments.** `xs.push(f(mut xs))` would lose what `f` pushed.
- **A program's own read-only method before its arguments.** It would match the built-in ones, but a builder that writes
  `self.add(self.lit(1), self.expr(x))`, where `expr` takes `mut self`, would copy the whole of `self` for each such call. It was
  built and counted: 20 more copies in Garlic, 9 in Ail-LLM, 22 in the compiler.
- **Refusing such a call in the checker.** The change can be behind a function value or a `ref`, so the checker would have to
  refuse calls that are right.
