# 1695. `gc.reserve(mb)`: free heap pages in memory before the program needs them

- **Status:** Accepted
- **Date:** 2026-12-22
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); number to be given by the integrator
- **Topic:** 06 — Memory
- **Spec rules:** `mem.gc.13` ([06-memory.md](../spec/06-memory.md)); issue kksimp/ail#2821

## Context

The first pass of a program that allocates much in parallel regions writes most of its heap pages for the first time.
Each is a page fault, and a region ends only when its slowest thread does. ail-llm's first 123-token prompt was 3.9%
slower at 12 threads on native Windows than with the pages touched beforehand (Ryzen 9 5900X).

ail-llm worked around it: set a goal of twice the bytes, let each thread fill a list, `gc.hint()`, set the goal back.
That leans on how the goal and `gc.hint` do their sums, writes every byte instead of a word a page, and runs a collection.

## Decision

`gc.reserve(mb int)` (`mem.gc.13`, experimental):

1. Under the allocation lock it counts the free pages from the bottom of the heap, takes those given back to the system
   as in use again, and moves the heap's top for the rest. The pages stay free: any thread may take one at once.
2. The addresses not in memory yet are touched in pieces of 4 MiB with no lock held. Linux 5.14 and later:
   `madvise(MADV_POPULATE_WRITE)`, one call a piece. Elsewhere an atomic add of 0 to a word of each page. Both leave
   what the page holds as it is, so a page another thread took meanwhile is safe.
3. `hg_release` keeps at least that many free pages until the next call; 0 ends it.

Each caller takes pieces until none is left, so `par for` over the pool with the same call in every iteration spreads
the work, and one call alone does all of it.

Measured on a 4-core cloud x86-64 host, 128 MB, medians of 3 (4 KiB pages; `AIL_HUGE_PAGES=1`):

| | ready | then 96 MB of lists on 4 threads |
|---|---:|---:|
| nothing | 0 | 27.2 ms; 16.5 ms |
| `gc.reserve`, one call | 39.3 ms; 29.5 ms | 12.9 ms; 13.3 ms |
| `gc.reserve`, `par for` | 10.8 ms; 6.3 ms | 9.5 ms; 9.7 ms |
| ail-llm's workaround | 19.5 ms; 11.0 ms | 11.0 ms; 8.6 ms |

## Rejected alternatives

- **The runtime starts the parallel touch itself.** No std call starts tasks behind the program's back (ADR 1651), and
  a call inside a task would have to nest a region.
- **Each call readies `mb` more.** Calling it twice would then double the memory; a floor can be asked for again.
- **An option of `gc.tune`.** That sets when collections run; this does work now and has a cost of its own.
- **Touch the whole heap region at the start.** It is 16 GiB, and most programs use little of it.
- **A trap when the memory cap leaves less room.** The call is about speed; the program may well fit without it.

## Consequences

The memory counts as the program's from the call on, so a program asks for about what its first pass takes. A program
that wants only a warm start calls `gc.reserve(0)` right after. Test: `tests/native/run/gc_reserve.ail`.
