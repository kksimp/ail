# 1482. A struct's list field keeps its header in the struct

- **Status:** Accepted
- **Date:** 2026-12-03
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer's standing goal of memory closer to C with no speed loss. No syntax and no new setting
- **Topic:** Native struct layout
- **Spec rules:** [mem.layout.7](../spec/06-memory.md)
- **Amends:** [ADR 1481](1481-small-struct-fields-in-place.md) (fields kept in place), [ADR 1423](1423-empty-lists-share-an-element-block.md) (empty lists)
- **Issue:** #2069

## Context

A list field was a pointer to a 24-byte list object (a 32-byte block) holding the length, the capacity and the elements
block. Since ADR 1423 an empty list has no elements block, but every struct still paid the header block: 300,000
`ref O(a: k, xs: [])` kept 300,000 header blocks (about 9 MB), and the Garlic browser's engine keeps 489,000 empty
list headers on x.com.

## Decision

A struct that may keep fields in place (ADR 1481's candidates) keeps each `List[T]` field's three header words in its
own slots (`Lower.inline_fields`, `compiler/mir/lower_layout.ail`). `p.xs` is the address of those words: it is a list
value like any other, so pushes, indexing, `mut` arguments and the runtime see nothing new.

- **Storing** a list into such a field copies its three words; the list stored is always one nobody else holds (the
  existing copy rules), so its old header block is garbage.
  *(2026-12-22, #2831)* The old header also gives up the elements block (its data word is set to 0). A stale word on a
  stack or in a reused block can still lead the collector to that header, and a list's scan marks the elements block
  after reading only as many elements as the header's length says. Elements pushed later through the struct were
  therefore freed while in use.
- **Copying** the struct copies the list deeply, then its words.
- **Map keys and sets:** the shape marks such a field `J` before its `L` shape; the runtime walks it at the field's
  address and steps three words (`map.ail`).
- **Moves:** `xs := s.xs` followed by `s.xs = []` copies instead of taking the list over (lower_steal.ail), since the
  binding is the struct's own words. The loop list reuse (ADR 0824) counts a read of a list's data word as an escape,
  so a list whose words were copied into a struct is not emptied and reused next iteration (reuse.ail).
- **Loops and calls through a `ref`:** `for x in r.xs` copies the list first when the body stores a field or element
  through any name, and a read-only argument `r.xs` on a path a local does not own is copied (ADR 1481), since a store
  through another name would now rewrite the words the loop or the callee reads.
- Generic, `std`, `unique` and packed structs keep the pointer; so do the elements of enum variants. The start-up
  image (Mac) computes such a constant at start-up, as for ADR 1481. `AIL_OPT_OFF=listinline` turns it off.

## Consequences

The issue's case drops from 56 to 42 bytes per object (the census shows no list header blocks). A struct with a
non-empty list is also one block smaller. A struct with a list field is 16 bytes larger in its own block.

## Options considered

- **A null header until the first push (the issue's proposal):** rejected. Every operation that changes a list through
  a place (`push`, `insert`, a `mut` argument) gets the header's address, not the field's, so a null field could not be
  filled in without new code at each of them; ADR 1423 rejected a null data word for the same reason.
- **One shared empty header:** rejected for the same reason: a push would change the shared header.
- **Only empty lists in place:** rejected. The words are the same either way, and a non-empty list saves its header
  block too.
