# 1478. An empty Map or Set makes its arrays at the first insert

- **Status:** Accepted
- **Date:** 2026-12-03
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer's standing goal of memory closer to C with no speed loss. No syntax and no new setting
- **Topic:** Native maps and heap
- **Spec rules:** [mem.layout.5](../spec/06-memory.md)
- **Amends:** [ADR 0568](0568-native-map-and-set-layout.md) (table object)
- **Issue:** #2047

## Context

`Map[K, V]()` and `Set[T]()` made three blocks: the table object, an entry array of 8 entries (192 bytes) and an index
(128 bytes). A program that keeps one table per node pays that for tables that stay empty: the Garlic browser's parser
kept a `Set[str]` per function scope, 77,000 live tables, most of them empty.

## Decision

A new table has no arrays of its own (`map_lazy`, `compiler/rt/native/map.ail`). `ecap` and `mask` are 0, `shift` is 63,
and `ents` and `index` both point at one shared 8-byte block of zeros made by `rt.init` (word 497 of the heap state
block, `HE_DATA` + 2; `gc_pin_empty` keeps it). A hash has its top two bits clear, so `hash >> 63` is slot 0 for every
key; slot 0 is empty, so every probe misses, in the runtime and in the inline probes `lower_mapfast.ail` writes, with no
new test on any path. The first insert finds `used == ecap` and rebuilds, which makes tables of 8. A copy of an empty
table shares the block too; `clear` of a big table goes back to it.

100,000 empty `Set[str]` and 100,000 empty `Map[str, int]` held in a list: 139 MB of live heap before, 75 MB after
(`AIL_GC_STATS`: the 200,000 entry arrays and 200,000 indexes are gone). Making an empty table is one allocation
instead of three.

## Not done here: the key cache of a `str`-keyed table

A `str`-keyed table object is still 368 bytes: 256 of them are the key cache ([ADR 0936](0936-native-map-key-cache.md)), inline in the object at +112.
Moving it in front of the entry array would make an empty `Set[str]` 128 bytes, but the seed's compiler writes the
cache's offset into the inline lookups of stage 1, and stage 1 runs with the tree's runtime: the move needs a seed
built with the new lookup first (two steps across a seed). Left for a follow-up.

## Rejected alternatives

- **A null `ents`/`index` and a test on every probe:** a branch on the hottest path of every lookup.
- **A shared empty table object:** a table is changed in place by its holder, so each needs its own object.
