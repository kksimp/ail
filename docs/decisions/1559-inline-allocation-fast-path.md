# 1559. Small allocations take the allocation cache at the call site

- **Status:** Accepted
- **Date:** 2026-12-10
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** Native code generation, runtime (heap)
- **Spec rules:** native.alloc.1

## Context

Issue #1974 (ask 2): a small allocation cost about 61 instructions in `rt.alloc_raw` alone. In the issue's loop
(`xs := [i, 2]`, 1 M times) that was 122 M of 184 M instructions, with `rt.list_news` another 30 M. The reason is
not the free list or the bump: once a program has started its thread pool (`MULTI`), every allocation first tries the
one-thread path (count against `H_FASTLIM`, which is 0 with threads), fails it, then takes the thread-cache path
(ADR 0943), inside a function with a frame, a `target()` test the backend does not fold, and the class worked out
from a size that is a constant at nearly every call site. A list literal makes two such calls inside a third.

## Options considered

### Option A — copy a specialised fast path into call sites (chosen)
A MIR pass (`mir/lower_allocfast.ail`) replaces `rt.obj_new` with a constant size of at most 56 bytes, and
`rt.list_news` / `rt.list_new` with a constant room of 1 to 29, by a copy of a leaf runtime function
(`rt/native/alloc_fast.ail`) folded for the constant arguments. The leaf serves both modes the runtime's own fast
paths serve (one thread: the shared class tables, counted against `H_FASTLIM`; threads: the running thread's cache)
and returns 0 for everything else; a 0 jumps to the original call. Only sites in a loop, or in a function of at most
80 MIR instructions (a constructor a loop calls), get copies, at most 64 a function.
- **Pros:** the issue's loop drops from 184 M to 90 M instructions (cloud x86-64, callgrind); the code is the
  runtime's, kept in one runtime file, so the fast-path rules stay in the runtime.
- **Cons:** larger code: the compiler's own executable grows 7% (23.2 to 24.9 MB).

### Option B — every site
- **Pros:** the checker's non-collector instructions drop 1.0% instead of 0.8%.
- **Cons:** the compiler's executable grows 19%; sites outside loops run once per call of a large function.

### Option C — test `MULTI` first in the runtime's fast paths
- **Pros:** 5 instructions less per allocation with threads, no code growth.
- **Cons:** 3 more per allocation on one thread: `ail check compiler/check/call.ail` (one thread) +2.5%. Rejected
  (ADR 1450 rule: nothing it slows lands).

### Option D — a one-block list (header and elements together)
Measured before as #1907 (-0.57% on the checker) and not landed; it changes the list layout every list kernel reads.

## Decision

Option A. The pass runs after `sroa`, `stackify` and `scalar_lists` (so it sees only allocations that stay on the
heap) and before `drop_unused`. A `--gc low-pause` build is left alone, so its barrier pass still sees each new
object's `rt.obj_new` call (ADR 1541). `AIL_OPT_OFF=allocfast` turns it off.

The leaf's returns are known: 0 or a new object, never an object at 0, so a `return` of the constant 0 jumps to the
call and any other `return` straight on, with no test. Where both meet in one value the copy tests it.

## Rationale

Speed for allocation-heavy code with no cost elsewhere: callgrind (cloud x86-64, the same tree with the pass on and
off against main `5a3bf52f`):

| program | main | this change |
|---|---|---|
| list-literal loop (#1974) | 184.0 M | 89.6 M (-51%) |
| tests/stress/gc_churn | 250.9 M | 244.9 M (-2.4%) |
| tests/stress/conc_gc | 351.7 M | 342.7 M (-2.5%) |
| tests/stress/gc_refcell, outside the collector | 2,410.7 M | 2,410.7 M (0.0%) |
| `ail check compiler/check/call.ail`, outside the collector | 784.6 M | 778.5 M (-0.8%) |

The collector's share moves by a few percent either way between runs of the same executable: the heap goal reads
the clock (ADR 1187), so collections fall at different points. AI understanding and readability are untouched: no
syntax, no visible behaviour; the block, its header, its contents and the counting are the runtime's.

## Consequences

- An object or list made in a loop costs about 25 instructions in the caller instead of two or three calls.
- When an element block is taken and the header's class then has nothing ready, the element block is left
  unreached (and counted, on one thread) and the call makes the list; the next collection frees the block.
- Constants of the runtime the pass names (`KIND_LDATA`, `KIND_ATOMIC`) are copied in the pass, as
  lower_barrier.ail copies the heap slots.
- A dynamic size (strings, `alloc_raw` from the runtime) still takes the runtime call.

## Rejected alternatives

- Option B: 19% larger executables for 0.2% more.
- Option C: slows one-thread programs.
- Option D: measured too small for its layout change.
