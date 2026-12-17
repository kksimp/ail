# 1579. Free dead temporary strings where their last use is

- **Status:** Accepted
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
the straight run of blocks where they are made, and puts a copy of `rt.free_str`
(`rt/native/heap_free.ail`) after the last use. The copy is a few instructions: one load of a gate word the collector
sets (`H_FREEOK`: at least 1 MB live in blocks a collection reads, the lazy sweep done, no low-pause marking, heap checks, leak report or limit
countdown, not Windows), the size, and a push on the running thread's free list for the string's leaf class.
- **Pros:** gcchurn 0.84 s to 0.47 s and 94 MB to 27 MB; gcints 0.66 s to 0.48 s, 446 MB to 381 MB (cloud x86-64,
  one thread). Every other measured program inserts no free or moves by under 0.2% of instructions.
- **Cons:** larger code at each site (about 30 instructions). A first version called the runtime (about 80
  instructions a free): on the Mac M2, whose collections are cheap, that was about 20% slower on one thread
  (gcchurn, gcints); the copy at the site brings gcchurn to +0.6% instructions over no frees.

### Option B — free unconditionally
- **Cons:** with little live data a collection is nearly free, so freeing loses: splitline +40% time, a churn loop
  with nothing live +13 to +38%. Rejected.

### Option B2 — a runtime call per free
- **Cons:** about 80 instructions a free, more than the collections it saves on fast hardware (M2: +20% on one
  thread). Replaced by the copy at the site.

### Option B3 — gate on all live bytes
- **Cons:** gcints keeps 400 MB in one pointer-free list the collector never reads; its collections cost nothing,
  so freeing there was pure cost (M2 one thread +6%). The gate counts only bytes a collection reads.

### Option C — lists, objects and callee-owned values too (plan sub-PRs b-d)
- **Cons:** the ceiling test finds nothing more to free on the real programs. Rejected until new evidence.

## Decision

Option A. The pass runs after `scalar_lists` and before `alloc_fast`. A `--gc low-pause` build is left alone.
`AIL_OPT_OFF=scopefree` turns it off. The plan's instruction bar (+0.5%) gives way to wall time and peak memory for
this change (coordinator), provided the real-host A/B shows no program slower.

## Rationale

Mac M2, base ab96d679 against the final head, medians of 7, an A/A pair within 1% (s1/base wall): one thread gcchurn
1.005 (RSS 83 to 29 MB), churnk with 2 MB live 1.015 (21 to 6 MB), gcints 1.023, churnk with nothing live 1.043 (the gate
test), jsonparse, regex_scan and objs_par 1.00; default threads gcchurn 0.770 (159 to 29 MB), churnk 2 MB 0.782 (133 to
7 MB), gcints 1.013, churnk with nothing live 1.028, the others flat. The coordinator accepted the empty-loop cost for
these gains.

Speed and memory for string-heavy code with a large live heap; nothing observable changes, no syntax. AI understanding
and readability are untouched.

## Consequences

- A freed block is reused by the next allocation of its class on that thread.
- `map_find` keeps its key in the map's last-key cache, so it is not counted as only reading its argument.
- The shared empty list data blocks are never freed; blocks in pages still owed to the lazy sweep are skipped.

## Rejected alternatives

- Option B: loses when little is live.
- Option C: no freeable bytes on the real programs.
