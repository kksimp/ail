# 1765. Native low-pause: an idle worker sweeps after the stop, beside the program

- **Status:** Accepted (off from batch 208 to batch 209, see "Switched off"; also after a mark that ends with idle workers: [ADR 1873](1873-low-pause-quiet-pool-with-idle-workers.md); a big block's share is swept outside the lock: [ADR 1892](1892-sweep-share-outside-the-lock.md))
- **Date:** 2026-12-24
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 23 — Compiler architecture
- **Spec rules:** none (no observable behaviour changes)
- **Builds on:** [ADR 1541](1541-low-pause-collector.md) (low-pause collector), [ADR 1540](1540-lazy-sweep.md) (sweep owed after the stop), [ADR 1764](1764-low-pause-debt-follows-marking.md) (quiet mark)

## Context

A low-pause mark runs beside the program, but the stop that ends it also
swept the whole heap when the process has threads: the lazy sweep of ADR
1540 was for one thread only. With ADR 1764 that stop is the longest thing a
collection does to a frame. One thread drawing frames, three idle workers:
the stop was all sweep, 2.7 ms on a mixed 0.9 GB heap and 6.4-6.7 ms on 0.5
GB of small objects (Apple M2), 14-18 ms at 1.6 GB on 4 shared x86-64 cores.

## Decision

Inside `--gc low-pause`, after a quiet mark (`H_IQUIET`, ADR 1764) of a
process with threads, the stop ends when marking does and the heap is swept
afterwards by one idle pool worker (compiler/rt/native/gc_bg.ail). The
default collector, programs with one thread and marks that begin with a busy
pool are unchanged.

1. The sweep is owed as in ADR 1540: the pages `[H_SWCUR, H_SWTOP)`. The
   allocator takes no owed page, the free lists are empty until pages are
   swept, and scope frees are off (`H_FREEOK`).
2. An idle worker (`gc_inc_help`, when no mark runs and pages are owed)
   takes the top `BG_PAGES` (256) owed pages under the allocation lock: it
   writes `H_SWBG` (heap word 510: state, first page, a count of ranges
   taken). It sweeps them outside the lock into a result block of its own,
   stores state "swept", takes the lock and joins: free lists and counts are
   added and `H_SWTOP` drops to the range's first page. One range is in hand
   at a time.
3. A thread that allocates sweeps too, from the bottom (`gc_lazy_pay_n`, up
   to the range in hand), paced so that the sweep is done by four fifths of
   the room to the next collection (`gc_inc_pace`) however little the worker
   gets to run. With threads it no longer pays a batch at every page request.
4. Whoever needs the whole heap swept (the next mark's start, `gc.stats()`,
   the memory limit, a reserve) waits for the range in hand, joins it and
   sweeps the rest itself under the lock (`gc_bg_take`).
5. The worker's sweeping time is added to the time spent collecting
   (`HG_GC`), as the stop it replaces was for every thread it held: the heap
   goal follows that share (mem.gc.5). Without this the share fell, the
   goal narrowed and collections came more often (M2: 16-17 against 10).
6. Judge by the longest frame, not by the pause: the stop is now tens of
   microseconds whatever the heap, and what a frame still pays is the
   bottom-up sweep and an empty free list.

### Who writes what the worker reads

The worker reads, outside the lock, the page-table entries, page mark bytes,
leaf mark bytes and block headers of the range in hand. Every other writer:

| Writer | Why it cannot meet a range in hand |
|---|---|
| Allocation (small, mid, large, thread caches, thread page runs) | Takes pages only from `heap_pages` (steps over `[H_SWCUR, H_SWTOP)`, the range in hand included) or blocks from the free lists, which hold only joined pages. Caches and runs are emptied in the stop (`tb_flush`), so none survives into owed pages. |
| Marker (headers, `H_PMARK`, `H_LMAP`) | No mark runs while pages are owed: a mark's start calls `gc_bg_take` first. |
| `he_extend` (a list growing in place: table entry and header) | `he_pages` refuses, under the lock, a block whose first page is owed, after its `heap_account` call, in which a mark can end. The header is written before the thread can park, so no later stop can make the page owed first. |
| Scope frees (`heap_free`) | Off while a sweep is owed (`H_FREEOK` 0). |
| The allocating thread's own sweep | Ends at the first page of the range in hand (`gc_bg_low`). |
| Page release (`hg_release`, `hg_reuse`) | Runs when the sweep has ended; `hg_reuse` only on pages just handed out. |
| A stop (`tb_flush`, a mark's start or end) | Waits for every thread to park. The worker parks only before it takes a range or in `lock`, after it stored "swept". |

The page table and the mark-byte arrays never move (set at `heap_init`).

Found by this audit: with threads `he_extend` wrote the header with a plain
store while a marker on another thread sets the mark bit with a swap
(`gc_inc_mark_cas`), so a mark could be taken off a block already scanned
(older than this change, a window of nanoseconds). It now swaps too.

### Ordering on ARM64, per hand-over

| Hand-over | What orders it |
|---|---|
| Stop to worker: the marks and the owed interval | The worker takes the allocation lock (acquire) after the stop's thread released it; the stop itself ends with the pool's wake. |
| Mutator to worker: a range is taken | `H_SWBG` is written under the allocation lock, and every write a mutator made to those pages was under that lock or before a stop. |
| Worker to joiner: the range is swept | The worker's last write is `atomic_store` of state "swept" (a release store, `stlr`); the joiner `atomic_load`s it (acquire) and holds the lock. `gc_bg_take` spins on that load. |
| Joiner to allocators: free lists, `H_SWTOP` | Written and read under the allocation lock. |
| `he_extend` and the marker: one header | `atomic_cas` on both sides. |

### Header bits in pages still owed

Added after the change landed in a batch: the table above lists writers that
meet a worker's range. A live block's header is also written by the program
while its page is only owed, and there the sweep's write (the mark bit off) and
the program's read-modify-write of other bits raced, under the worker and under
another thread's paced batch. Either write could be lost: a `ref` cell stayed in
use after its `mut self` method returned (`trap[own.ref.7]` in `std.net.http2`,
about one gRPC exchange in a thousand under load), or a block kept its mark bit,
so the next collection did not look into it and freed what it held.

Every pair that can meet on one live header:

| Writers | What makes them safe |
|---|---|
| The sweep (a worker or a paced batch) and the program | The sweep takes only the mark bit off, atomically, while pages are owed and there are threads (`gc_sweep_unmark`). `refcell_enter`, `refcell_leave`, the shown bit and a list block's kind (`flat.ail`) compare-and-swap while a mark runs or pages are owed (`hdr_shared`). |
| A marker beside the program (a pool worker, a paying thread or a mark helper, ADRs 1541 and 1761) and the program | The marker sets the bit by compare-and-swap (`gc_inc_mark_cas`, `gc_inc_work`); the program does too while `H_MARKING` is set. Plain mark stores (`gc_mark_in`, `gc_inc_drain`) run with one thread or a stopped world. |
| A marker and the sweep | Never at once: a mark starts only after every owed page is swept (`gc_bg_take`). |
| A mark helper in a stopped collection (ADR 1761, kksimp/ail#3410) and the program | The program is stopped, and a helper works only inside the collection that asked for it. |
| `he_extend` and the sweep | `he_pages` refuses a block in an owed page. |
| The allocator's born-marked header (`gc_inc_black`) and anyone | The block is not published yet. |

**The fast path.** `refcell_enter` and `refcell_leave` test one word,
`H_HDRSLOW` (`hdr_slow`), which `gc_hdr_flag` sets again after every write of
`H_MARKING`, `H_SWTOP` or `H_SNAPCHECK`: where a mark starts and ends
(`gc_inc.ail`), where a sweep becomes owed and ends (`gc_lazy.ail`), where a
worker gives back the rest of its range (`gc_bg.ail`) and at start-up
(`gc_snapcheck.ail`). It goes on only inside a stop or before the program's
code runs, and `refcell` code has no safe point between its test and its plain
store, so no thread can be between the two when it goes on. It goes off when
the last owed page is swept, by a release store after the headers are written,
and is read with an atomic load. The default build's code is unchanged.

Cost in a low-pause build, x86-64, 100 million empty `mut self` calls on 64
cells: with nothing owed, two more instructions for each enter and leave pair
than before (3.8% of the loop's instructions), and 320-346 ms against 250-268
ms. A build of the change with exactly the old instruction count still took
289-316 ms, so most of that difference is where the code landed. ARM64 under
qemu: level. While pages are owed each call pays a compare-and-swap, about
2,150 ms. Rejected: the sweep's marks in a word of their own (no atomics, but
every block would cost memory and every marker would change).

### A program that stops, starts a child or ends in the middle of a sweep

- A stop for any reason waits for the range in hand (above); the rest stays
  owed across the stop, or is swept in it by `gc_bg_take` when a mark starts.
- A child (`proc.run`, `proc.start`): the child of `clone`/`fork` makes only
  system calls before `execve`: it takes no lock and allocates nothing.
- The end of the program does not wait for a sweep: `exit` ends the worker
  with the process, and nothing on disk or in another process depends on
  the sweep.

### Verification

`AIL_GC_VERIFY=snapshot-poison` is `snapshot` (ADR 1541) and also:

- fills every block a sweep frees, past its two list words, and every page
  given back unread, with `GSC_POISON` (odd, no address), so a block freed
  while in use is seen at once and not when it is reused;
- holds a thread where the sweep meets another one: after a range is taken,
  before it is declared swept (`gsc_widen`), before a list grows in place
  while the sweep is above it (`gsc_reach`), and in `he_extend` between
  reading a header and swapping it while a mark has not reached the block
  (`gsc_marked`);
- exits 70 when a block in an owed page is about to grow in place
  (`gsc_held`): that race needs a write inside nanoseconds, so the rule is
  checked and not the damage.

tests/stress/gc_lowpause_sweep.ail: two threads allocate records, grow lists
of strings in place, double the room of other lists, drop values and sleep
for varying times; a child is started between rounds; every kept value is
checked. The gate's stress suite now runs every stress program low-pause
under `snapshot-poison`. Each fault below was planted in turn (cloud, x86-64,
8 runs each; the unchanged runtime: 0 of 8):

| Planted fault | Runs that failed |
|---|---|
| The allocator's sweep may enter the range in hand | 8 of 8 |
| `gc_bg_take` joins without waiting for "swept" | 3 of 3 (hangs or dies) |
| `he_extend` stores the header plainly | 8 of 8 |
| `he_pages` does not refuse a block in an owed page | 7 of 14 |

## Measurements

One thread drawing frames, three idle workers. Apple M2, three rounds each:

| Heap | | before | after |
|---|---|---|---|
| mixed, 0.9 GB | 99th frame, ms | 11.32-11.37 | 10.47-10.61 |
| | longest frame, ms | 12.07-13.34 | 10.92-11.12 |
| | stop per collection, ms | 2.65-2.74 | 0.03-0.04 |
| small objects, 0.5 GB | longest frame, ms | 15.54-17.45 | 11.09-11.27 |
| | stop per collection, ms | 6.36-6.74 | 0.03 |

Median frames were the same. Those runs were made before point 5 and
collected 16-17 times against 10 (7 against 5); with point 5, on 4 shared
x86-64 cores, the counts are equal (5 and 5, 9 and 9) and CPU time is within
the spread (5.6-6.7 s against 5.4-7.0 s). 4 shared x86-64 cores, 1.6 GB:
longest frame 21.8-24.9 ms to 15.4-18.1 ms, the stop 14-18 ms to 0.4 ms. One
worker sweeps 1.6 GB in about 40 ms, four or five frames.

The final code on the same M2, two rounds each, with point 5 and the
`he_extend` rules:

| Heap | | before | after |
|---|---|---|---|
| mixed, 0.9 GB | 99th frame, ms | 11.34-11.48 | 10.53-10.58 |
| | longest frame, ms | 11.93-12.85 | 12.03-12.55 |
| | stop per collection, ms | 2.63-2.86 | 0.03-0.05 |
| | collections | 10 | 12 |
| | CPU, s | 6.4 | 6.4-6.5 |
| small objects, 0.5 GB | 99th frame, ms | 10.85-10.88 | 10.58-10.80 |
| | longest frame, ms | 15.12-15.43 | 11.49-12.27 |
| | stop per collection, ms | 6.52-6.54 | 0.03-0.05 |
| | collections | 5 | 6 |
| | CPU, s | 5.7 | 5.6-5.7 |

The stop is gone; the mixed heap's longest frame does not move, because it is
a frame inside a mark and not the stop. Then the stress programs ran low-pause
under `snapshot-poison` for 20 minutes on the M2: 1,291 runs, none failed
(`gc_lowpause_sweep` 646 of them).

A hard-limit finish in the set-up phase can still stop for 27-29 ms (before
and after): it marks in the stop, and is not the sweep's.

## Rejected alternatives

- **Sweep in the stop with more threads** (`gc_par_sweep`, as before):
  the stop stays proportional to the heap; 2.7-6.7 ms on the M2 at 0.5-0.9 GB.
- **The worker sweeps under the allocation lock:** frames of 52-57 ms; the
  worker held the lock the frame thread needed.
- **Several workers, a range each:** one word per range in hand and a join
  that is no longer "the top of the interval". One worker already finishes
  in a few frames; more is for a later change if a measurement asks for it.
- **Swaps on the sweep's side too, so a block may grow while it is swept:**
  a swap per large block in the sweep, and a rule nobody can test; refusing
  the growth costs one copy of a list that would have grown in place, only
  during a sweep.
- **After every low-pause mark, not only quiet ones:** with a busy pool no
  worker is idle, so the allocating threads would pay the whole sweep in
  batches; the stop's parallel sweep is better there.
- **Leave the goal's accounting alone:** more collections for the same
  program (M2, above).

## Switched off

`gc_bg_may` answered no from 2026-12-25, before this decision was in a seed. With the header writes made safe
(above), `tests/stress/gc_lowpause_refcell_sweep.ail` still failed on one of two Linux machines under
`AIL_GC_VERIFY=snapshot-poison`: a marked block pointed to an unmarked one. Until the cause is known the sweep of
a process with threads stays in the stop, as before. The code, its table of writers and the tests stay, so the
change that switches it on again is the one line in `gc_bg.ail` and the fix.

Corrected the same day: the program that failed was built by a stale compiler, which had the new runtime but not the
compiler half of the header fix (`gc_swap` of `rt.hdr_shared` and `rt.hdr_slow`). The gate's cache had published it
(`tools/gate/fanout.sh build` now always rebuilds the CLI). So those failures are no sign of a second fault.

Switched on again the same day, after that test passed 1,000 of 1,000 runs with `AIL_GC_VERIFY=snapshot-poison` and
200 of 200 without it, on that machine with a right compiler.

A hang of `tests/stress/gc_lowpause_sweep.ail` on Windows, seen while this change waited to land, was not the sweep's:
the same program hung in the same way with the sweep off. It came from a change to `time.sleep_ms` that was in the
same batch and was taken out before it landed. Without that change the program passes with the sweep on, 200 of 200
runs each on macOS and Windows.
