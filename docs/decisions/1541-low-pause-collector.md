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

*To be filled: start and finish stops, slices paid by allocation, mark
buffers, black allocation, the goal.*

### Verification (lane E)

1. `AIL_GC_VERIFY=snapshot` (`gc_snapcheck.ail`, heap words 294-296): when a
   mark ends, before its sweep and with the world stopped, the mark bits are
   saved in a side bitmap (one bit per 16 heap bytes, mapped once) and
   cleared, the heap is marked again from the roots on one thread, and the two
   are compared. A reachable object the first mark left unmarked stops the
   program with `gc verify snapshot: a reachable object was not marked`, its
   kind, block size and heap offset, exit 70. Then the first mark's bits go
   back, so the sweep frees what it would have. The default collector calls
   it at the end of every collection, so it also checks the parallel mark
   (ADR 0944); the incremental mark calls it from its finish stop. With
   `AIL_GC_STATS` it prints how many marked objects the second mark did not
   reach. `AIL_GC_VERIFY=snapshot-drop` leaves one list out of the saved bits,
   so the check must fail: its own test.
2. Marked objects that are unreachable at the finish are counted, not
   trapped. A snapshot mark keeps everything reachable when it began, and an
   object dropped during the mark is floating garbage until the next
   collection; trapping on it would fail every correct run.
3. `tools/stress/gc_lowpause.sh [PATTERN]` builds every `gc_*`, `task_*`,
   `chan_*`, `par_*` and `net_serve_gc` program of `tests/native/run` that has
   a golden, in each collector mode the CLI offers (`--gc default` and
   `--gc low-pause`), and runs each with the snapshot check at the default
   thread count and one thread, with the default goal and with
   `AIL_GC_GROWTH=25`, against its golden. It first checks that
   `snapshot-drop` fails. Four programs target the barrier:
   `gc_lowpause_lists` (element stores, swap, insert, `remove_at`, sort,
   `clear`, `extend`), `gc_lowpause_maps` (replace, remove and re-insert,
   growth), `gc_lowpause_refs` (`ref` chains relinked, enum payloads and
   closures overwritten) and `gc_lowpause_tasks` (lists passed over channels
   into old tables, `par for`).
4. `tools/perfbench/latency/srvlat` is a server over a local socket:
   `srvlat.ail` listens with `std.net` (so an automatic build is low-pause),
   one task per connection keeps its share of 200,000 sessions, and
   `srvlat_client.c` times each round trip; `srvlat.c` is the C twin.
   `run.py --gc auto,default,low-pause` builds AIL in each mode and reports
   p50, p99, p99.9, the worst request, the requests over 5 ms, the
   collector's worst pause and the server's peak RSS.

## Rejected alternatives

- **Trap on marked objects that are unreachable at the finish (verify):**
  under a snapshot mark they are floating garbage, correct by design.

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
- **New global slots for the mode and the flag:** unsafe until a seed that
  knows them is pinned (an older seed puts the program's global 0 there).
