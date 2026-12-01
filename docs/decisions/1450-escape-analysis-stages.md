# 1450. Escape analysis for #1974: measure what stays on the heap first, then widen the existing passes

- **Status:** Accepted
- **Date:** 2026-12-01
- **Decided by:** AI (delegated, ADR 0076), non-syntax calls delegated by the designer through the coordinator
- **Topic:** 23 — Compiler architecture; 25 — Optimization strategy
- **Rules:** no new rule (`native.sroa.1-2` and `native.stack.1-2` are the existing ones). No new syntax
- **Issue:** #1974; scoping note in the project library (`gc-scoping/1974-escape-vs-young-generation.md`)
- **Builds on:** [0012](0012-memory-rd-tracks.md) (the allocation ladder)

## Context

#1974 reports allocation and collection at 26 to 38% of a browser page load. The scoping note
recommended escape analysis over a young generation. Reading the compiler showed that much of it
exists: `sroa.ail` replaces struct objects that stay in one function (up to 16 slots, no calls),
`stack.ail` keeps struct and enum objects that are only lent to calls in the frame
(`native.stack.1`, up to 128 bytes), and `sret` returns objects through the caller's frame
(`native.stack.2`). The question is what these passes leave, not whether to add a first one.

## Decision

1. **Stage 1 (this ADR): a report, no code change.** `AIL_ESCAPE_REPORT=1 ail build FILE` adds notes
   that count, per allocation kind, the first use of each remaining heap allocation site that
   keeps it from being replaced or lent (`compiler/mir/escape.ail`). Static site counts.
2. **Stage 2: widen the existing passes where the report shows mass, each one measured.** Each change
   is its own PR with callgrind instruction counts and peak heap on `tests/stress`, `gc_churn` and the
   perfbench programs before and after; a change that slows any of them does not land.
3. **No new frame-object machinery and no collector change.**

## Evidence

The compiler itself (`compiler/main.ail`), 23,124 remaining sites in user code (`rt.*` excluded):
about 12,000 are stored into an object or pushed to a list (`rt.list_push`: 3,720 structs, 4,747 lists),
which only a container's own escape would free; 2,528 struct objects go to a user call that keeps them;
1,328 reach a jump argument (a value joined from branches); 1,212 are returned; **795 struct objects and
about 300 enum objects are used only locally and still not replaced** (slot stores that SROA does not
accept, and enum kinds, which SROA skips). Lending an object to a call that only writes its slots would
free 54 sites. Full table: `gc-scoping/escape-report-compiler-main.txt`.

## Stage 2 measurement (2026-12-01): the static counts do not predict the gain

The report was refined: of the 795 local-only structs and about 300 enums, **872 are lent to calls only
and are not in the frame because their function hits the 24-word frame budget** (`STACK_MAX_WORDS`,
`stack.ail`); 49 have a slot stored more than once; 2 join a block parameter; 2 are over 16 slots.
So the lever was the frame budget, not SROA. Raising it to 64 words was tried: `ail check
compiler/check/call.ail` (callgrind, deterministic) went from 1,345,923,010 to 1,555,441,139
instructions (+15.6%), `alloc_raw` unchanged at 121.7 M (no allocation was removed), and `gc_find`,
`gc_mark_in`, `gc_scan_in` and `gc_sweep` grew by 80, 46, 42 and 19 M: a bigger frame is more
conservatively scanned stack, with stale words that keep dead objects alive. Reverted.

The same profile shows why the target is small: `rt.obj_new` is 0.33% of instructions; the allocation
cost is lists (`list_alloc`, `list_alloc_like`, `list_grow`) and strings. Garlic's profile in #1974
agrees (`alloc_raw` 5.7%, `list_alloc` 1.7%, `alloc_str` 1.1%).

**Decision:** do not widen SROA or the frame budget. The next stage targets small lists and strings:
a list takes two heap blocks (header and data; `list_alloc` calls `alloc_raw` twice) and empty lists
take one (#1907). That is a separate ADR, measured with the same callgrind comparison.

## Consequences

The large remaining mass is objects stored in
containers; a program with many of them (Garlic's DOM and layout records) needs a collector change or
in-place lists of structs, which is a separate decision after stage 2 is measured on Garlic itself.

## Rejected alternatives

- **A new frame-allocation pass:** `stack.ail` is one; widening it is cheaper than a second.
- **Counting at run time first:** needs a counter in every allocation; the static report is enough to
  choose the first target, and dynamic weight is measured by callgrind per candidate change.
