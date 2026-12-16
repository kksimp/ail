# 1579. Free dead temporary strings where their last use is

- **Status:** Proposed (merges once the Mac wall-time A/B shows gains and no loss)
- **Date:** 2026-12-16
- **Decided by:** AI (delegated, ADR 0076; the coordinator's call, as no syntax changes)
- **Topic:** Native code generation, runtime (heap)
- **Spec rules:** native.scopefree.1

## Context

Beat-C plan slice S1: programs that make many short-lived strings while a large heap stays live pay for every
collection by marking the live heap again. A string whose block no one can reach after its last use could go back to
the free list at once, so the next allocation of that size reuses it and collections come less often.

The plan's ceiling test (share of allocated bytes freeable at scope end): gcchurn 97%, splitline 100%; reqlat,
jsonparse, json_roundtrip, wordfreq, fasta and the compiler's own check about 0%. That is under the plan's bar (30% on
two real programs), so only strings are done; lists, objects and callee-owned values are not built.

## Options considered

### Option A — free proven-dead fresh strings, only when the live heap is large (chosen)
A MIR pass (`mir/scopefree.ail`) finds strings returned by runtime functions that always make a new block, whose every
use only reads them (a borrowing runtime call, a user function whose parameter is only read, an address load) inside
the straight run of blocks where they are made, and inserts `rt.free_str` after the last use. The runtime
(`rt/native/heap_free.ail`) chains the block on the running thread's free list, and does nothing while a collection,
the lazy sweep's debt for that page, or verification is in progress, or when less than 1 MB is live.
- **Pros:** gcchurn 0.84 s to 0.47 s and 94 MB to 27 MB; gcints 0.66 s to 0.48 s, 446 MB to 381 MB (cloud x86-64,
  one thread). Every other measured program inserts no free or moves by under 0.2% of instructions.
- **Cons:** about 60 instructions a free: gcchurn +13% and gcints +29% instructions, though faster in time and memory.

### Option B — free unconditionally
- **Cons:** with little live data a collection is nearly free, so freeing loses: splitline +40% time, a churn loop
  with nothing live +13 to +38%. Rejected.

### Option C — lists, objects and callee-owned values too (plan sub-PRs b-d)
- **Cons:** the ceiling test finds nothing more to free on the real programs. Rejected until new evidence.

## Decision

Option A. The pass runs after `scalar_lists` and before `alloc_fast`. A `--gc low-pause` build is left alone.
`AIL_OPT_OFF=scopefree` turns it off. The plan's instruction bar (+0.5%) gives way to wall time and peak memory for
this change (coordinator), provided the real-host A/B shows no program slower.

## Rationale

Speed and memory for string-heavy code with a large live heap; nothing observable changes, no syntax. AI understanding
and readability are untouched.

## Consequences

- A freed block is reused by the next allocation of its class on that thread.
- `map_find` keeps its key in the map's last-key cache, so it is not counted as only reading its argument.
- The shared empty list data blocks are never freed; blocks in pages still owed to the lazy sweep are skipped.

## Rejected alternatives

- Option B: loses when little is live.
- Option C: no freeable bytes on the real programs.
