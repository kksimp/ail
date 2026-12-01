# 1423. Empty lists share an element block with no room

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer's standing goal of memory closer to C with no speed loss. No syntax and no new setting
- **Topic:** Native lists and heap
- **Spec rules:** [mem.layout.1](../spec/06-memory.md)
- **Amends:** [ADR 0562](0562-native-heap-size-classes-and-header.md) (list object and its element block)
- **Issue:** #1907 item 1

## Context

`[]` and `List[T]()` made two heap blocks: the 24-byte list object and an element block of room for one element
(`list_alloc` clamped the capacity to 1 so a one-element list was a 16-byte block). A syntax tree full of empty
child lists, as the Garlic browser's JavaScript engine builds, paid 48 bytes and two allocations for each.

## Decision

A list made with no room (`list_alloc(0, size)`, `list_news(0)`, `[0 for _ in 0..0]`) has capacity 0 and points its data
word at one of two shared heap blocks of payload size 0: kind 3 (elements may hold references) or kind 11 (they never
do, the `List[int]`, `List[float]` and sized-integer lists). The two blocks are made by `rt.init` (`empty_init`); their
addresses are words 495 and 496 of the heap state block, and every collection marks them (`gc_pin_empty`), so they
need no global slot. Because the blocks are ordinary heap blocks, the collector, the kernels, the start-up image and
`list_data_atomic` (which keeps the "elements hold no reference" fact through a first push) see nothing new. Nothing is
ever stored in them: `cap` is 0, so every push takes its slow path, and `list_grow` takes the first step from 0 to 1,
as the old list took its first push in place. A list of in-place structs takes its room from the block's header
(native.flat.1), which is 0 here, so its first push also allocates a block. Before `empty_init` has run, a list gets a block as before.

A one-element list is as big as before (the first push allocates the 16-byte block); a list that is never pushed to
is 32 bytes smaller by one block, and its creation is one allocation, not two.

## Options considered

- **A null data word and a header flag for "elements hold no reference":** rejected. The runtime has about 300
  reads of the data word, and a null needs every one audited; the shared block keeps the invariant "data is a block".
- **Shared blocks outside the heap (like the shared boxes):** rejected. The start-up image dump would need to learn a third
  kind of object and it runs only on the Mac, where this lane cannot test it.
- **A new global slot for the blocks:** rejected. A slot needs a `RT_GLOBALS` bump, and the seed's compiler,
  which builds stage 1, would put a program constant in it.
- **A first push to 4 elements:** rejected. A one-element list would grow from 16 to 48 bytes.
