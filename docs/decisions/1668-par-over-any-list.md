# 1668. A written `par for` runs on the pool over any list

- **Status:** Accepted
- **Date:** 2026-12-22
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer asked for what Lyric Studio waits on (2026-12-22)
- **Topic:** 11 — Concurrency
- **Spec rules:** [conc.par.8](../spec/11-concurrency.md), [conc.par.13](../spec/11-concurrency.md), [std.font.15](../spec/std-font.md)
- **Relates to:** [ADR 0911](0911-default-automatic-parallel-loops.md), [ADR 1143](1143-split-loops-parallel-head.md)

## Context

A chunk of a parallel loop took its elements only from `lo..hi` or from a local list whose elements were not lists.
`[f(p) par for p in parts]` over a list of lists (#2852) and `[f(y) par for y in indices(h)]` over any unnamed list
(#2775; `std.image`'s rotate, flip, resize and compose among them) ran in order, and nothing said so for a
comprehension. A body with `List[T]()` ran in order too (#2728): the scan refused every constructor with type arguments.

## Decision

- **Unnamed lists get a name.** The lowering evaluates a list the loop makes (call, literal, slice, comprehension,
  `keys()` and the like) once, before the region. A field or element is read where it lies, only when the body can't
  change it.
- **Lists of lists run on the pool** when the list is one nothing else can change while the loop runs (a parameter,
  a local's own object). Each chunk then reads the elements in place, as a parameter's are read; before, a chunk
  copied every struct element it took. A list something else may hold runs in order, with a warning.
- **`List[T]()`, `Set[T]()` and `Map[K, V]()`** with no arguments count as `[]` does.
- **`ail check` warns** about a `par for` comprehension that will run in order (conc.par.13), as it does for a loop.
- **`for row in s.rows` reads in place** when the body only writes other fields of `s` (#2859). Two field paths from
  one root that part at a field hold different values; a call reaches the root only when it is given it.
- **`font.paint_into`** paints on a `List[u8]` in place (#2867): an `Image` holds immutable `bytes`, so a form that takes
  an `Image` would still copy it.

## Consequences

- Only a written `par` gains the new forms. A loop the compiler chose keeps its old limits: small loops over lists of
  lists are common, and each would pay a region test.
- A comprehension with an `if`, or one that takes tuples apart, still runs in order, and now says so.

## Rejected alternatives

- **An error instead of a warning when a `par` runs in order.** The result is right, and the reason may be a type the
  checker accepts and the lowering doesn't.
- **Copying each row in its chunk.** It would keep the pool but cost a copy of the whole table each run.
- **Dropping the loop's copy whenever the body names another field.** A bare method call, a bare field name or a path
  through a `ref` can still reach the list; those keep the copy.
