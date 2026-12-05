# 1541. Native: a low-pause collector, chosen automatically for programs that serve

- **Status:** Accepted (built in slices; each section below is filled by the PR that builds it)
- **Date:** 2026-12-05
- **Decided by:** Kaleb (2026-12-05: automatic choice for servers, the flag and `ail.pkg` only override it, no syntax, no speed loss for batch programs); the mechanism by AI (delegated, ADR 0076)
- **Topic:** 23 — Compiler architecture
- **Spec rules:** mem.gc.11 (when the collector is chosen, `--gc`), mod.pkg.13 (the `ail.pkg` `gc` key); mem.gc.12 held for the incremental mark's guarantee, if it has an observable one
- **Builds on:** [ADR 0944](0944-parallel-gc-marking.md), [ADR 1529](1529-parallel-sweep.md), [ADR 1540](1540-lazy-sweep.md)

## Context

The collector stops every thread for its whole mark. A server holding 200,000
sessions (`tools/perfbench/latency/reqlat`) pauses about 40 ms with four
threads and about 100 ms with one, after ADR 1529 and ADR 1540 took the sweep
out of the pause; the pause grows with the live data. C and Rust serve the
same load with a worst request of 0.3 to 1.8 ms. Marking in slices while the
program runs needs a barrier on pointer stores, which costs a program that
does not serve 2 to 5% for pauses it does not need, so the collector is
chosen per build.

## Decision

### Mode and barrier contract (this PR)

1. Heap state word 292 (`H_GCMODE`) holds the build's collector: 0 default,
   1 low-pause, set once at start-up. Word 293 (`H_MARKING`) is 1 while a mark
   runs in slices. Heap words, not global slots: a new global slot is unsafe
   until a seed that knows it is pinned.
2. The mark is a snapshot at its start (SATB): an object reachable then is
   marked, and an object allocated during the mark is born marked. Before a
   store overwrites a word that may hold a heap pointer in an object that may
   be older than the mark, the old word goes to the marker:
   `if hs(H_MARKING) != 0: gc_wb(old)` (`gc_mode.ail`). Stores that fill a
   new object need none. The runtime calls `gc_wb` / `gc_wb_range`; compiled
   code inlines the test and calls `gc_wb` on the slow path.
3. In a default build `H_MARKING` is never set, so the runtime's barriers are
   a load and a branch never taken, and compiled code has none.

### Choosing the collector (lane A)

*To be filled: which entry points make a build low-pause, `--gc`, the
`ail.pkg` key, byte-identical default builds.*

### Barrier in compiled code (lane B)

*To be filled: the MIR op, the store sites covered and the classes left out
with their reason, x64 and a64 code.*

### Barrier in the runtime (lane C)

*To be filled: the audit table of runtime stores into existing objects.*

### Incremental mark (lane D)

`compiler/rt/native/gc_inc.ail`. In a low-pause build `heap_account` hands
each allocation to `gc_inc_account`, which starts a mark where the default
collector would collect, and pays the mark while it runs.

1. **Start (a stop):** finish any lazy sweep, flush the thread caches, mark
   from the roots (registers, stacks, globals) onto the mark stack, then let
   the threads go. No object is scanned in the stop. The leak report and
   `AIL_GC_VERIFY` keep the stop-the-world collector.
2. **Black allocation:** while marking, `H_FASTLIM` is 0 and the thread caches
   stay empty, so every allocation takes the locked slow path, which sets the
   new block's mark (a leaf string's side-map byte).
3. **Pacing:** the mark gets a quarter of the goal's allocation (`room`). Each
   byte allocated owes `ratio / 16` units of mark work, where a unit is a byte
   scanned and a pointer found costs 48; `ratio` comes from the last mark's
   work, so the mark ends near the default collector's goal. Past
   `start + 2 * room` the mark finishes at once.
4. **Slices:** one thread pays at most 128 KiB of work per slice. With
   threads, the debt is paid after the allocation lock is let go, on the
   thread's own mark stack (mark bits set by compare-and-swap, so an
   allocator's header write is never lost); what a slice leaves goes to the
   shared stack. Idle workers mark while a mark runs. An object larger than
   16 KiB is scanned 16 KiB at a time, the rest queued as its next address
   plus 1.
5. **Finish (a stop):** take every thread's stack, drain what is left, then
   sweep (lazily, ADR 1540). A mark finishes when no stack holds work.
6. **The concurrent block lookup:** `gc_find` skips a class's page being
   filled past `H_BUMP`; those words change one after the other when the
   allocator takes a new page, and a pair read across the change can hide a
   live block. The marker's lookup (`gc_inc_find`) counts the window only in
   the block's own page, and rejects a header whose size does not fit the
   block.
7. **Goal:** the heap goal is four fifths of the default's, for the garbage
   made during a mark. Words used: 297-299 and 444-447.
8. **The sweep's pace:** while pages are owed, an allocation sweeps one batch
   per MiB and the heap takes pages at its top rather than sweeping 32
   batches at once, so the owed sweep does not become a pause.

No observable guarantee is added, so mem.gc.12 stays unused.

Measured on the cloud host (4 cores), `reqlat` with 200,000 sessions and 2
million requests: worst GC pause 31 to 67 ms default, 0.15 to 1.9 ms
low-pause; worst request 36 to 67 ms default, 1.3 to 3.6 ms low-pause; p99.9 request 37 µs default, 28 to 34 µs low-pause; wall time 1.8 s
default, 2.2 to 2.4 s low-pause, about 28% more (the barrier and the
slow-path allocation), a cost only server builds pay;
peak RSS 434 MB default, 413 MB low-pause. Default builds are unchanged: the
added code runs behind `H_GCMODE` or `H_MARKING`.

### Verification (lane E)

*To be filled: `AIL_GC_VERIFY=snapshot`, the stress runs in both modes, the
latency numbers.*

## Rejected alternatives

- **Low-pause for every program:** 2 to 5% slower pointer-heavy batch code
  (compilers, binarytrees) for pauses they do not need (Kaleb, 2026-12-05).
- **Write tracking by page protection (no compiler barrier):** measured on the
  cloud host: `mprotect` of a 512 MB heap takes 3 to 5 ms each way and a
  write fault 5.6 µs, and the marker's own mark-bit writes in object headers
  would fault in every slice.
- **Incremental update (a barrier on the new value, rescanning dirty
  objects):** needs a final rescan bounded by the writes during the mark,
  where SATB's final stop is bounded by the mark buffers; and stacks would
  need rescanning at the end.
- **Generational collection:** shortens collections of short-lived data, but
  a full collection of a large live heap still pauses for its whole length.
- **A collector thread that marks beside the program:** costs a core a
  one-thread program does not have; the threads that allocate pay instead,
  and idle workers help.
- **Helpers marking under the allocation lock:** the first build did; every
  allocating thread waited on the markers, and the finish came early with a
  full stack, 130 ms pauses.
- **Scanning a large object whole in one slice:** a 2.5 MB list block made a
  20 ms slice.
- **New global slots for the mode and the flag:** unsafe until a seed that
  knows them is pinned (an older seed puts the program's global 0 there).
