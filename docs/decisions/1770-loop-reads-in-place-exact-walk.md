# 1770. A loop over a parameter's list: the walk for shared objects is exact, and channels stay shared objects

- **Status:** Accepted
- **Date:** 2026-12-24
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 23 — Compiler architecture
- **Spec rules:** none (`expr.loop.3` and `own.ref.4` say what a loop sees; that is unchanged)
- **Builds on:** [ADR 0067](0067-ref-access.md) (`ref` cells)

## Context

`for x in p.field`, with `p` a parameter or `self` without `mut`, must see
the list as it was when the loop began (`expr.loop.3`). `p` may be the
contents of a caller's `ref` cell, which a call in the body can change
through another copy of the reference (`own.ref.4`), so such a loop copies
the list first. Since 2026-12-16 the copy is left out when no call the
function makes can reach that cell: its parameters hold no `ref`, pointer,
closure or synchronised object (`ref_free`), or they hold only closures and
synchronised objects and every call is given `ref_free` values
(compiler/mir/lower_forcopy.ail).

kksimp/ail#3406 showed two loops that only read and still copied the whole
list on every call, 0.9 ms for 0.05 ms:

1. the walk behind `ref_free` gave up 12 types deep and answered "may hold a
   `ref`" for a type that held none;
2. the function passed `self`, which held a `Channel[int]`, to a method.

## Decision

1. **The walk is exact.** `holds_no_cell` reads each struct and enum once,
   with a set of the names seen. A name that comes again adds nothing: it
   holds itself, and its other fields decide, or it was free the first time.
   So the walk ends for types that hold themselves, costs one visit a type
   and has no limit on depth.
2. **A channel, an atomic and a mutex stay shared objects for this rule.** A
   call given one keeps the loop's copy. Anyone who adds a shared type puts
   it on the same side (`_ => false`) unless this ADR is replaced.

## Why channels are not let through

A channel or an atomic of plain values hands out no place: an atomic holds a
number, a channel passes each value on. It looked safe to give one to a call
and read the list in place, and that was built and measured (case 2: 933 to
51 microseconds). It was taken out again: a callee that holds a channel can
wait on it for another task, and the rule's argument, that nothing the callee
is given reaches the caller's cell, says nothing about what happens while it
waits. The copy stays until that is settled.

## Measurements

The issue's first program, one call: 956 microseconds before, 41 to 48
after. The second (a channel beside the list): unchanged, 891 to 933.

## Rejected alternatives

- **A larger depth limit.** Still wrong for some type, and a limit was only
  there to end the walk, which the set of names does.
- **A list of names on the path instead of a set of names seen.** That is
  what was there: correct, but a type with many fields of the same types is
  walked once a path, which grows without the limit.
- **Let channels and atomics of plain values through.** Above: not shown
  safe while a callee can wait for another task.
