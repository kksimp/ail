# 1334. Lists of `int` and `float` are never scanned and weigh an eighth in the GC goal

- **Status:** Accepted
- **Date:** 2026-11-28
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)), from issue #1644 (the ail-llm memory research)
- **Topic:** 06 — Memory
- **Spec rules:** [mem.gc.5](../spec/06-memory.md)
- **Amends:** [ADR 1311](1311-large-lists-grow-in-place.md)

## Context

Only strings, bytes and lists of bytes or bools had the never-scanned kind. The element block of a `List[int]` or
`List[float]`, which holds no reference, was marked word by word at every collection and counted in full toward the
heap goal. A program that keeps hundreds of MB of numbers (the KV cache of ail-llm) paid a scan of all of it per
collection and a goal that scaled with it.

## Decision

- After every optimisation pass that matches `rt.list_new` or `rt.list_new_for` by name, a pass
  (`compiler/mir/scalar_lists.ail`) renames those calls to `rt.list_news` and `rt.list_new_fors` when the value they
  define is a list of `int`, `float` or `f32`. These allocate the element block with the never-scanned kind
  (`KIND_ATOMIC`), which the collector does not read and the goal counts an eighth of.
- A list that regrows (`list_grow`, `list_reserve`, in-place growth in `heap_extend.ail`) keeps the kind of its old
  block, so a list built by pushes stays never-scanned.
- The type comes from the call's result. The two places that held references in a value typed `List[int]` (the
  image dump's roots and kinds, the text keys of `sorted(by:)`) now give the value the type `List[?]`.
- The goal's slack and `HG_TRIAL_LIVE` are not changed: the weighed live bytes already drop to an eighth for such
  data, and a lower goal for data the collector does read would cost time (`gc_heap` needs the wide slack).

## Rejected alternatives

- **Decide at run time from the element's value.** A float or int can look like an address; a wrong guess frees a
  live object.
- **Flip the kind with an extra call after each creation.** Costs a call per list and hides the list from
  later passes; renaming costs nothing.
- **A tighter slack above 48 MiB.** Measured no gain once the weight is an eighth; risks time for pointer-rich heaps.

## Amendment, 2026-12-28: a literal of narrow elements

A literal such as `[r, g, b, 255.to_u8()]` is made by `rt.list_new` whatever its element type, with one 8-byte word of
room per element. The rule above left out elements under 8 bytes, because every other list of them already has the
never-scanned kind. So the collector read such a literal's words as if each were an element. The elements fill only the
front of them; the rest is what an earlier block left there (mem.gc.2: a short block isn't cleared).

- The program never reads those words, so nothing in use was lost. A dead object could stay a little longer, and
  `AIL_GC_VERIFY=snapshot` (ADR 1541) stopped sound low-pause programs: it found a list that pointed to an unmarked
  object. The 3D checks did this at random.
- A list from `rt.list_new` whose elements are under 8 bytes now gets the never-scanned kind too.
- `snapshot-poison` can't show it, because it overwrites what a sweep frees. The stress suite now runs each program
  once with plain `snapshot` as well (`tests/stress/gc_lowpause_narrow_literal.ail`).
- Rejected: give the literal a block of the elements' real size. It saves a few bytes per literal, but every place
  that makes a list by `rt.list_new` would have to pass the size.
