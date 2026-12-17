# 1581. A `str`-keyed table's key cache is a block of its own, shared and empty until a key is found

- **Status:** Accepted
- **Date:** 2026-12-16
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); issue #2686, found by the regex lane of the beat-C plan
- **Topic:** 25 — Optimization strategy
- **Spec rules:** [native.map.3](../spec/23-native.md); amends native.map.1 and the key cache of [ADR 0936](0936-native-map-key-cache.md)
- **Builds on:** [ADR 1148](1148-map-lookups-compiled-into-the-caller.md), [ADR 1578](1578-word-key-tables-and-pointer-free-entries.md)

## Context

A `Map[str, _]` object was 368 bytes: 112 of header and the 32-word key cache of ADR 0936. That is over the 232-byte inline allocation
limit, so every empty one went through `alloc_mid`, and `map_lazy` zeroed the cache a second time after `alloc` had. Callgrind put an empty
map at 523 instructions (200,000 maps: 105 million), against about 100 for a small object. `regex.captures` makes one for every call, even
when the pattern has no named group, and JSON objects and per-record maps pay the same.

## Options considered

### Option A — the cache is a separate 256-byte block, `+112` points at it (chosen)

The table object is 120 bytes. `+112` points to the shared zero block (`HE_MAP`, which `map_empty_init` now makes 256 bytes) until a lookup
first finds a key; that lookup allocates the table's own block. The inline probe reads the cache through one more load and needs no null
check, because the pointer is never zero. A rebuild, clear or copy zeroes a block of the table's own in place, or leaves the shared one. The
block is heap kind 11: its words are entry addresses inside the entries array the table already holds, and the cache is cleared whenever
that array is replaced, so the collector need not read them and the stores need no barrier. An empty table is now about 205 instructions
(from 523); a table that finds a key pays one 256-byte allocation, once.

The layout changed under inline probes that older seeds wrote into programs, so `rt.map_lazy_cache` (false in the source, replaced by true
by `lower_rt_flag` in a runtime this compiler lowers) picks the layout, as `kinds_as_enums` does for ADR 1068. A runtime a seed lowers keeps
the 368-byte object.

### Option B — a smaller inline cache (8 words)

176 bytes fits the inline path, but the cache then hits less in programs that cycle through more keys, and it changes the slot mask the
inline probes use. Rejected.

### Option C — a larger inline allocation limit for tables

Rejected: it moves the cost to zeroing 368 bytes, which an empty table never uses.

## Consequences

- No syntax change. Results, order and traps are unchanged.
- `compiler/mir/lower_mapfast.ail` reads the cache through the pointer; every other reader goes through `map_cache_base`.
