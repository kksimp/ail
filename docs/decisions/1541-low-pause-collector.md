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

4. A build is low-pause when its lowered runtime holds `rt.net_sys_listen` or
   `rt.nlo_listen`: every listening socket is made by one of them (`net.listen`
   and so `http.run`, the TLS listeners, `net.listen_unix`; Windows goes through
   `net_sys_listen`). The test runs right after `lower_rt`
   (`compiler/mir/lower_gcmode.ail`, one dispatch line in `lower.ail`), on the
   functions the program really reaches, so a program that only imports
   `std.net` to dial out stays default. A UDP socket is not a listener.
5. `ail build --gc low-pause|default` and the root package's `package ... gc
   low-pause|default` (mod.pkg.13) override it; the flag wins, a dependency's
   key chooses nothing, any other value is an error. The driver
   (`main.ail runtime_gc`) adds `fn gc_pick_low_pause` or `fn gc_pick_default`
   to the runtime's text, which the lowering looks for, as it already does for
   `lim_loop_polls`. The choice is part of the build cache key, so editing
   `ail.pkg` rebuilds. Carrying the flag to the cache key takes about 25
   lines of `main.ail`, more than the one hot-file line ADR 0823 allows.
6. A low-pause build lowers `rt.gc_lowpause_start` (`gc_select.ail`,
   `hset(H_GCMODE, 1)`), `rt.gc_wb` and `rt.gc_wb_range`, gives
   `rt.store_wb_on` (the runtime barriers' test, false as written so a default
   build folds the barriers away) the body of `rt.gc_wb_on_lowpause` (`H_MARKING != 0`)
   before the inliner runs, calls the first at each return of
   `rt.init` (after `heap_init`, before `main` and its constants), and carries
   the note `gc\tlow-pause` in `Module.notes`. Later passes ask
   `gc_lowpause_module(m)` (lane B's barrier pass); the driver never prints
   the note.
7. A default build changes nothing: no note, no extra function, no call. On
   the cloud host, with the same runtime text, 217 of 221 programs (every
   perfbench program, the compiler itself, every example but four) build to
   the same bytes as before this section; the four are the examples that
   listen (`http2_hello`, `http_router`, `loopback`, `static_server`), now
   low-pause. Like any new runtime file, `gc_select.ail` moves the line
   numbers that traps inside later runtime files print.
   The gate's `build_cache` suite checks the choice by comparing executables:
   a batch program equals its `--gc default` build, a listener equals its
   `--gc low-pause` build, and the `ail.pkg` key and the flag over it.

### Barrier in compiled code (lane B)

*To be filled: the MIR op, the store sites covered and the classes left out
with their reason, x64 and a64 code.*

### Barrier in the runtime (lane C)

*To be filled: the audit table of runtime stores into existing objects.*

### Incremental mark (lane D)

*To be filled: start and finish stops, slices paid by allocation, mark
buffers, black allocation, the goal.*

### Verification (lane E)

*To be filled: `AIL_GC_VERIFY=snapshot`, the stress runs in both modes, the
latency numbers.*

## Rejected alternatives

- **Choosing by the source text (an import of `std.net`, like the task
  runtime's choice):** a program that only dials out, or a library that has a
  listener the program never calls, would pay the barrier for nothing.
- **A field on `Module` for the mode:** `Module` is built in many places; the
  note needs no new field and survives the inliner like the other notes.
- **A new `ail.pkg` line (`gc low-pause` on its own):** the `package` line
  already holds the settings of the whole program (`caps`, `unsafe`).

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
