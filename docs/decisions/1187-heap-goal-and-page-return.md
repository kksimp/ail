# 1187. The heap sizes itself and gives memory back

- **Status:** Accepted
- **Date:** 2026-11-26 (amended 2026-12-28)
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); asked for by the designer as edge idea 1. No syntax and no new setting
- **Topic:** Native heap and collector
- **Spec rules:** [mem.gc.5](../spec/06-memory.md)
- **Amends:** [ADR 0564](0564-collection-trigger-and-sweep.md) (the collection trigger)
- **Amended by:** [ADR 1464](1464-heap-goal-held-to-free-memory.md) (on Linux the goal is held to the memory the system has free), [ADR 1560](1560-gc-pause-counts-held-threads.md) (a pause counts once for each thread it holds; the floor's cap scales with them), [ADR 1563](1563-heap-floor-doubles-while-data-grows.md) (the floor doubles at once while most of each cycle's allocation survives)

## Context

The collector ran by two fixed numbers: no collection before 32 MiB had been allocated, and the next after three
times the live bytes. A program that needs 8 MB sat at 48 MB, and a heap peaked near four times its live data. No
page ever went back to the system. In the hands-on trial (`opus-ail-trial.md`, 2026-11-25) memory was 4 to 6 times
the C twin's, the largest gap against C the trial found.

## Decision

The trigger is a goal the runtime adapts (`compiler/rt/native/heap_goal.ail`):

- **Goal.** The next collection comes after `live x slack` bytes, at least a floor. The slack starts at 1 and the
  floor at 4 MiB, so the heap peaks near twice the live data.
- **Guard.** Each collection is timed. While collections take more than 6% of the run time of the last few cycles
  (each cycle counts half as much as the one after it), the slack grows by a half and the floor doubles, to at most
  3 and 32 MiB: the old fixed values. Under 3% the slack falls by a quarter; under 0.75% the floor halves.
- **Page return.** After a sweep, the lowest free pages are kept for the next cycle (the goal, a quarter more and
  16 MiB, and never under three quarters of what the last collection kept). Free runs of 8 pages or more above them are
  returned: `madvise` with `MADV_FREE_REUSABLE` on macOS (and `MADV_FREE_REUSE` when a page is taken again, so the
  system's count stays right), `MADV_DONTNEED` on Linux. A byte per page (`H_PMARK`, value 2) records it.
- **Windows** keeps its pages for now: the goal applies there, the return does not (amended below: a low-pause build
  gives them back).

## Options considered

- **Lower the two fixed numbers (2 times live, 4 MiB):** rejected. Programs that allocate fast with a large live
  set would pay for the extra collections with no way back.
- **A setting such as Go's `GOGC`:** rejected. "No settings" is the claim; the guard does what a user would tune.
- **Widen by how little a collection frees:** rejected for now. It saves marking while a heap only grows, but the
  first cycle after growth stops overshoots at the peak, which is the number users see.
- **Return every free page after every sweep:** rejected. The next cycle takes them again and pays a page fault
  for each.
- **Return pages from a timer thread:** rejected for now; a program that stops allocating keeps what it had at its
  last collection. Follow-up if a server shows it.
- **A moving or generational collector:** out of scope (roots are conservative, ADR 0562).

## Rationale

ADR 0076 order: nothing changes for the program or its diagnostics, and nothing for the reader. Speed and memory
decide, and the guard bounds the cost in time: a program that collects a lot ends at the old values.

## Consequences

- `heap_goal.ail` is new; `heap_init` and `heap_pages_try` (heap.ail), `gc_collect` (gc.ail) and `gc_thresh`
  (leak.ail) each gain a call. The allocation fast paths, marking and the sweep are unchanged.
- Small heaps collect more often: the first collection is at 4 MiB, not 32 MiB.
- A free page's contents may be discarded; nothing read them before (a reused page is zeroed or filled).
- Test `gc_give_back`.
- Mac, 2026-11-26, against main 79e58f73 (`heap-goal-ab-2.txt` in the project library; best of 5 wall times, median
  peak resident memory): `regex_scan` 0.847 s to 0.609 s and 37 MB to 11 MB; `gc_heap` 0.720 s to 0.601 s and
  1692 MB to 933 MB; `objs_par` 35 MB to 7 MB and `splitline` 34 MB to 10 MB (0.059 s to 0.061 s); the trial's
  wordfreq on 100 MB of text 384 MB to 251 MB at the same time (C twin 134 MB). The other 20 programs are within
  2% in time, bar `mandelbrot` and `fields` (4 ms and 2 ms runs, 5% and 3%).
- No gain where collecting is costly: the trial's LRU stays at 48 MB (C twin 8 MB; held at twice live it is 25 MB
  and 10% slower), `gcchurn` and `lzr` keep their size. Worse: `gcints` 896 MB to 995 MB, and the compiler
  building itself 1987 MB to 2076 MB (30.9 s against 31.3 s); both end at the old slack, and the peak depends on
  where a collection falls while a large list grows.
- Not measured: the memory a program holds after a spike. The job could not read another process's resident size
  on the runner; the peak of the spike program fell from 333 MB to 294 MB.
- Not done: page return on Windows (amended below), return while a program is idle.

## Amendment 2026-12-28: the collector's clock on Windows

Decided by: AI (delegated, ADR 0076). `hg_now` read the counter's frequency and then the counter through one word that
all threads share. Threads that mark at once in a low-pause build could take one for the other and get a time that is
days off, which counted as time spent collecting and let the goal widen. The two now have a word each. Rejected: words
per thread, which the helper threads of a one-thread program do not have.

## Amendment (2026-12-28): a low-pause build gives pages back in pieces

The return was one call for each free run, made inside the collection: in its stop, or under the allocation lock when a
lazy sweep ended. After a program had let go of 1.9 GB, one `madvise` of 1,395 MB took 51 ms on Linux x86-64, and every
thread that allocated waited for it. A build that promises short stops (mem.gc.11) cannot do that.

- **Low-pause builds** now only note, when the goal is set, from which page on the free ones may go
  (`compiler/rt/native/heap_give.ail`). What is kept is computed as before. An idle worker takes a piece of 32 pages
  (half a megabyte) under the lock and marks it given, lets the lock go, and then calls the system. While every worker
  is busy, and in a program with no pool, an allocation on the slow path gives one piece, after it let the lock go.
- **Meeting a piece.** Nobody can: its pages are neither free nor a block's until the call is over (amendment of
  2026-12-29 below). Nobody else reads or writes a free page.
- **A new collection** or an owed sweep stops the return; the next goal decides afresh.
- **Other builds** return everything at once, as before: their collections stop the program anyway, and a program that
  allocates no more after its last collection still gets everything returned.
- Cost: a low-pause program with no pool that stops allocating keeps what was not yet returned.

Linux x86-64, 4 cores, slowest single allocation of a 1.6 MB list after 1.9 GB were let go: 46 to 62 ms before, 1.3 to
3.8 ms after (6 runs each). Four threads that allocate, 9 peaks each: 3 to 81 ms before, 1.9 to 18.5 ms after. A
program that peaks six times in five seconds: 5.5 to 5.7 s before, 5.0 to 5.1 s after. The memory it settles at is the
same.

Apple M2, a third of the data: slowest allocation 3.0 to 3.2 ms before, 0.2 to 0.3 ms after (8 runs each). Four threads:
up to 9.2 ms before, at most 1.3 ms after. The six-peak program took 2.28 to 2.32 s before and 2.40 to 2.41 s after in a
first round of three runs, and 2.29 to 2.51 s before and 2.23 to 2.34 s after in a second one of six, with as many
collections: no difference that lasts. The footprint it settles at is 714 MB in both (once 765 MB after, in seven runs).

Rejected:

- **Smaller calls inside the stop:** the sum is the same 51 ms.
- **Pieces of 2 MB for idle workers, and counting the time of the calls as time spent collecting:** tried on the M2 alone
  and together, no gain.

Test: `tests/stress/gc_lowpause_give.ail`. `AIL_GC_VERIFY=snapshot-poison` starts the return at the lowest free page and
holds each piece before its call; with pages that can be handed out meanwhile, every run loses data or crashes.

## Amendment (2026-12-28): a low-pause build gives pages back on Windows too

A game that needs 2.5 GB of heap while it loads and 440 MB while it is played kept the 2.5 GB. Measured on Windows (4
processors, 1 GB, `VirtualFree` with `MEM_DECOMMIT` in calls of 512 KB): 54 microseconds for half of the calls, 344 for the
longest, 118 ms in all; 3.6 ms per GB to commit it again, and 0.6 to 0.7 microseconds for the first touch of each 4 KB.
Private bytes and working set both fall by what went back.

- **Low-pause builds** decommit the pieces of the amendment above. `hg_reuse`, which every taker of free pages calls
  first, commits them again. A commit the system refuses ends the program with `run.limit.2`, as when the heap cannot grow.
- **A window of time.** A page that goes back and is needed again costs about 180 microseconds per MB, and a program
  that fills and empties its heap every few seconds would pay that each time. So pages go back only at the first
  collection after a window ends, down to the most that any collection in the window needed (live bytes and what the
  next cycle keeps). A window is 2 seconds long. When more than a quarter of what went back is in use again within about
  8 windows, windows get twice as long, up to 64 seconds; after 16 windows of one length
  they get half that length, down to 2 seconds. Less than 64 MB is not worth the walk.
- **A free page must not be touched.** On Linux and macOS a stray read of a page given back finds zeros or old words; on
  Windows it ends the program. The mark, the sweep, the checks of `AIL_GC_VERIFY` and the leak report ask the page table
  before they read a page, and free lists hold blocks of pages in use only. `gc.reserve` touches free pages with the lock
  let go, so no piece goes back while a caller is at work (`RS_BUSY`), on every system.
- **Other builds** on Windows keep every page, as before.

Windows, 24 processors, a program that fills 300 MB and drops it, private bytes: once, 459 MB before and 110 to 124 MB
after 4 seconds; every second, nothing goes back; every 5 seconds, it goes back two or three times and then stays. A
fill takes 22 ms, and about 50 ms more when all of its pages had gone back. The window halves again after 16 quiet ones,
so such a program pays for one dear fill about every two minutes. Accepted: without that a program whose behaviour
changes would keep its memory for good.

Rejected:

- **`DiscardVirtualMemory`:** 3.4 ms for 512 KB, and private bytes do not fall.
- **A fixed wait:** a program whose peaks come a little further apart than it pays every time.
- **Catching the fault and committing there:** the system's own calls that write to a page would fail instead of faulting.

Test: `tests/stress/gc_lowpause_give.ail` also runs `gc.reserve`, whole-file reads and lists that grow in place beside the
return. Under `AIL_GC_VERIFY` there is no window.

## Amendment (2026-12-29): nobody waits for a piece

The first version left the pages of the piece in hand free, and a thread that was handed one waited for the system's
call, with the allocation lock held. The call takes 10 to 350 microseconds, but a giver that loses its processor inside it
is away for as long as the system likes, and then every thread that allocates waits.

- The pages get a tag of their own in the page table (7) and leave the free-run index before the lock is let go. After
  the call the lock is taken again for a moment, and they are free pages marked as given (`hv_finish`, `hr_free`).
- No walk of the page table had to change: a page with a tag it does not know was stepped over already.
- The half megabyte cannot be handed out during the call. Two callers cannot do without it and wait: a program at its
  memory cap, before it gives up (`run.limit.2`), and `gc.reserve`, with the lock let go.
- `AIL_GC_VERIFY=snapshot-poison` ends the program when a thread keeps the lock for two seconds while a piece is held
  (`gsc_hold_giver`). With the wait put back, `tests/stress/gc_lowpause_give.ail` fails in every run.

Rejected: letting the lock go while waiting. The taker is in the middle of its search, and every caller of
`heap_pages` would have to expect that others changed the heap.
