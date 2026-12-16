# 1578. Tables of numbers keep pointer-free entries, and a word key hashes, probes and inserts in one call

- **Status:** Accepted
- **Date:** 2026-12-16
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); slice S2 of the beat-C plan (the designer, 2026-12-15, asked for AIL to match or beat C and Rust)
- **Topic:** 25 — Optimization strategy
- **Spec rules:** [native.map.2](../spec/23-native.md); amends native.map.1
- **Builds on:** [ADR 1148](1148-map-lookups-compiled-into-the-caller.md), [ADR 0568](0568-native-map-and-set-layout.md), [ADR 0936](0936-native-map-key-cache.md)

## Context

The S0 everyday-ops table (`beat-c-plan/results/S0.md`, cloud x86-64) put the map rows at 1.25 to 2.1 times the best of C and Rust:
`map_mix` 2.14x C, `set_member` 1.65x, `map_iter` 1.45x. Callgrind and the heap census of `map_mix` showed two causes that are not the
table's design:

1. The entries array of every table is heap kind 3, scanned word by word, so a `Map[int, int]` of a million entries is read by every
   collection although no word in it can be a pointer (72 MB of entries in the census at 4 million operations).
2. `m[k] = v` or `s.add(k)` of a new `int` key ran eight calls (`map_set`, `map_find_after_miss`, `map_find`, `map_probe`,
   `map_hash_missed`, `map_append`, `map_index_put`, `map_found`), about 175 instructions an operation against about 40 for a table
   written by hand, and each lookup wrote its two memo words through the store barrier call.

## Options considered

### Option A — pointer-free entries block for number tables, and one probe loop for word keys (chosen)

The lowering marks a table by `vmode` 0 and `vinfo` 1 when its key is `int`, a sized integer, `bool` or `char` and its value (a set has
none) is one of those or `float`. The runtime then allocates the entries array as kind 11, which the collector never reads. For a word key
(`kind` not 1, at most 15) `map_find`, `map_set` and `map_add` hash, probe and, for a new key, append in one function each
(`map_find_word`, `map_ins_word`): the empty slot the probe ends at is the new entry's index slot, and the memo words take plain stores
because a word key is not a pointer and `laste` points into the entries array its table already holds. The index is no longer zeroed a
second time (`alloc` returns zeroed memory). Measured on the cloud box (best of nine, ms; C twin in brackets): `map_mix` 464 to 353
[194], `set_member` 909 to 692 [511], `map_iter` 273 to 205 [199]; `map_counts` and `map_struct` unchanged within noise. Output of all five
is byte-identical.

### Option B — a 23-bit hash tag in every index word

A probe skips a slot whose tag differs without reading its entry. Built and measured: correct, but no gain overall (`map_mix` 323 to 377 ms,
`set_member` 854 to 723, `map_counts` 507 to 414, all inside run-to-run noise of 10 to 15%), and it changes the index layout that the
inline probes of a seed read whole, so it needs a lowering-set flag and a seed cycle. Rejected until a measurement shows a gain.

### Option C — leave the tables as they are

Rejected: the gap in the S0 table is mostly instructions and collector work, not memory layout.

## Floor

At 4 million operations over 2 million keys `map_mix` still reads about 1.9 cache lines an operation against 1.0 for an open-addressing
table with the key and value in the slot, because iteration order is insertion order (type.map.1) and so the index points to a separate
entries array. That second read is the remaining gap; it is documented, not planned away.

## Consequences

- No syntax and no spec change except native.map.2. Runtime layout of the table object is unchanged; only the heap kind of the entries
  array depends on `vinfo`.
- A table made by the runtime itself (set algebra, `set_from_list`, records) keeps kind 3.
