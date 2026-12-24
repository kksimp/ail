# 1767. Native low-pause: the common allocation during a mark takes the short way

- **Status:** Accepted
- **Date:** 2026-12-24
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 23 — Compiler architecture
- **Spec rules:** none (no observable behaviour changes)
- **Builds on:** [ADR 1541](1541-low-pause-collector.md) (low-pause collector), [ADR 0943](0943-per-thread-allocation-caches.md) (thread caches), [ADR 1764](1764-low-pause-debt-follows-marking.md) (quiet mark)

## Context

While a low-pause mark runs in a process with threads, the threads' own
caches stay empty and every allocation is born marked from the thread's
black cache (`gc_inc_alloc`). The way there was long: `obj_new`, `alloc_mid`,
`alloc_slow`, `budget_check`, the tests for mid-size and large blocks,
`gc_inc_alloc` with two divisions, then `gc_inc_pay`, which mostly found
nothing due. Counted on the frame benchmark (x86-64): about 370 instructions
for an allocation during a mark against about 20 outside one. At 44,000
objects a frame that is the larger part of what a frame inside a mark costs
over one outside, and after ADR 1765 it is what is left of the longest frame.

## Decision

Inside `--gc low-pause`, with threads, during a mark: `gc_inc_quick`
(compiler/rt/native/gc_inc.ail) serves an ordinary block of at most 232
bytes from the thread's black cache when the cache has one ready, no limit
check is due (`LIM_TICK`), no heap check counts blocks and no slice of the
mark is due. It is asked first by `obj_new` when its fast path found no
block (`obj_new_miss`) and at the top of `alloc_slow`. Everything else takes
the path that was there: a refill, a leaf block, a block over 232 bytes, a
due slice.

- **The debt is paid as before.** The debt grows only when a refill counts
  its bytes (`heap_account`), and `gc_inc_pay` does nothing below
  `GI_SLICE_MIN`. `gc_inc_quick` reads the same figure (`H_IOWED`, or
  `gc_inc_due` in a quiet mark) and declines at `GI_SLICE_MIN`, so the same
  allocations pay the same slices. No refill and no slice gets longer, and a
  thread that allocates large blocks never reaches the function.
- **No new state.** No heap word, no change to a header's layout, and the
  threads' own caches stay empty during a mark. The black cache is the
  thread's own and is read with no lock, as `gc_inc_alloc` already did.
- **No stop falls inside.** The collector stops threads only where they
  park, and the function has no call that parks. A mark that ended before
  the call left the black cache empty (`tb_flush` in the stop), so the
  function declines.
- **The default collector** runs one more test in `alloc_slow` and in the
  miss path of `obj_new`, neither on a fast path.
- A task's allocation limit (run.limit.7) is charged at refills, so a task
  over its limit traps at its next refill, as it does outside a mark.

## Measurements

x86-64 cloud container, instruction counts (callgrind), frame benchmark with
4 MB of garbage a frame, 200 frames, low-pause:

| | before | after |
|---|---|---|
| Instructions per allocation during a mark | about 370 | about 165 |
| Whole run | 9,782 M | 9,599 M (-1.9%) |
| Allocations served by the long path | 967,842 | 46,814 |

Default collector, fixed heap goal: frame benchmark 9,322.08 M to 9,322.09 M;
build-a-tree 7,726-7,738 M before, 7,727-7,746 M after (the runs overlap).
Wall times in the container vary more than the change.

Apple M2, one thread drawing frames with 8 MB of garbage a frame, three idle
workers, 600 frames, three rounds, frame times in ms (da26c3bf2 against
3d1ce44d6):

| Heap | | Median | 99th | Longest | CPU s |
|---|---|---|---|---|---|
| Mixed 0.9 GB | before | 8.20-8.32 | 10.50-11.04 | 11.48-82.39 | 6.4-6.5 |
| | after | 8.20-8.21 | 9.94-10.05 | 10.27-10.67 | 6.4 |
| Objects 0.5 GB | before | 8.27-8.36 | 10.80-10.97 | 11.21-11.88 | 5.7 |
| | after | 8.27 | 10.09-10.23 | 10.25-10.57 | 5.6 |

The 82 ms frame was in one of the three runs before. Collections and stops
are unchanged (12 and 5-6; 0.02-0.05 ms each). The stress programs in a loop
under `AIL_GC_VERIFY=snapshot-poison` for 20 minutes: 1,303 runs, none red.

What is left: the 99th frame, which lies inside a mark, is about 1.8-2.0 ms
over the median (it was 2.3-2.7). That is the most the first rejected
alternative below could still win, and part of it is the barrier and the
marking the thread pays, which that plan does not remove.

Planted faults, each built into the stress programs and run 6 times under
`AIL_GC_VERIFY=snapshot-poison`:

| Fault | Caught |
|---|---|
| The header written without the mark | gc_lowpause_sweep 6/6, conc_gc 6/6 |
| The page's byte of `H_PMARK` not set | gc_lowpause_sweep 6/6 |
| The caches not emptied when a mark starts | gc_lowpause_sweep, gc_churn, conc_gc 6/6 each |
| The caches not emptied when a mark finishes | gc_lowpause_sweep 6/6 |

| A scanned block handed out uncleared, by `gc_inc_quick` | gc_lowpause_sweep 6/6, gc_lowpause_nested 6/6 |
| The same, by `gc_inc_alloc` | gc_lowpause_sweep 6/6, gc_lowpause_nested 6/6, gc_churn 5/6 |
| The same, by `gc_inc_black` | gc_lowpause_reuse 6/6, gc_lowpause_nested 4/6 |

The last three needed a new check. A block born marked is never scanned, so
it is cleared even when its caller asked for uncleared words; a missing
clearing showed only when the mark ended before the caller filled the block:
once in ten runs of two programs for `gc_inc_alloc` under
`AIL_GC_VERIFY=snapshot`, never for `gc_inc_quick`, which cannot end a mark.
Under `snapshot-poison`, which writes a fixed word over every freed block,
`gsc_born` (gc_snapcheck.ail) now reads each block of a scanned kind as it is
born marked and reports that word. Looking for the word when the mark ends
was tried first and rejected: a block made outside a mark may keep old words
(ADR 0564; a parked task's block does), and the check fired on those.

Checks: every tests/stress program low-pause under snapshot-poison three
times and default once (32 runs), the gc, task, chan and par native run
programs low-pause under snapshot-poison with and without `AIL_THREADS=1`
(180 runs), all green; ARM64 Linux under emulation green; macOS and Windows
builds succeed.

## Rejected alternatives

- **The threads' own caches serve during a mark, the fast paths adding a
  heap word to the header** (the first plan for this ADR). About 30
  instructions an allocation, but a load and an add on every fast path of
  the default collector or a second set of fast paths chosen per build, a
  new rule for every refill, attach and task move, and the debt paid in
  lumps at refills. This change gets a little over half of that with none
  of it; the rest can follow if the Mac figures ask for it.
- **Pay the debt only at refills.** A refill's debt can exceed one slice
  (`GI_SLICE_MAX`), so either a refill pays several slices in one go, a
  longer single stall, or the debt outruns the payments and the mark ends
  at its hard limit in a long stop.
- **Skip the test for a due slice.** One load, or about 24 instructions in a
  quiet mark; without it the pacing changes.
