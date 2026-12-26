# 1449. A binding takes a field's object when the next statement overwrites the field

- **Status:** Accepted
- **Date:** 2026-12-01
- **Decided by:** AI (delegated, ADR 0076), non-syntax calls delegated by the designer through the coordinator
- **Topic:** 7 — Ownership; 23 — Compiler architecture
- **Rules:** no new rule; `own.val.1` holds and `own.val.2` already lets an implementation share storage. No new syntax
- **Issue:** #1987

## Context

```ail fragment
struct S
    xs List[int]?

fn put(s ref S, v int)
    mut xs := s.xs else []
    s.xs = none
    xs.push(v)
    s.xs = xs
```

This is the pattern a program uses to keep an empty list out of an object. `mut xs := s.xs` copies
the list (`own.val.1`), so a loop of `n` calls copies `0 + 1 + ... + n` elements: 80,000 pushes took
1.6 s. `elide_moves` drops a copy whose source is a local that is not read again, but a path through a
`ref` is never stable (`own.ref.1`: another holder can change what lies behind it), so it keeps the copy.

## Decision

When a statement binds a field path (`let`, with or without `else`) and the next statement of the
same block assigns `none` or `[]` to the same path (`a.b.c`, rooted at a name), the binding takes the
object over and no copy is made. Between the two statements nothing runs, so nothing can read the old
object through the field, and the assignment then drops the field's hold on it: the binding is the
only holder, which is what the copy would have given.

Anything else keeps the copy: another field, any other assigned value, a statement between them.

The lowering is `compiler/mir/lower_steal.ail`, with one call in `note_let_rest` and one test in
`copy_if_place`.

## Evidence

`tests/native/run/steal_field.ail` covers the taken-over case at 30,000 pushes and four cases that
must still copy. The issue's program: 80,000 pushes 1.6 s before, 1 ms after, same result on 1, 2 and
4 threads.

## Rejected alternatives

- **A general move-out of `ref` fields:** needs the effect and alias information of every call in
  between; the adjacent-statement form covers the pattern and cannot be wrong.
- **A `take` on the field in source:** a syntax change, and the program above would still copy.
- **Copy on write for lists:** `own.val.2` allows it, but it adds a count to every list for one pattern.
