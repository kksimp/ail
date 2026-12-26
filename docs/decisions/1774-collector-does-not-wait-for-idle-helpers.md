# 1774. Native: the collector does not wait for a mark helper that holds no work

- **Status:** Accepted
- **Date:** 2026-12-25
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 23 — Compiler architecture
- **Spec rules:** none (no observable behaviour changes)
- **Builds on:** [ADR 1761](1761-mark-helpers-for-one-thread.md) (mark helpers), [ADR 1762](1762-mark-helpers-sweep.md) (they sweep too)

## Context

A program with no tasks marks and sweeps with up to three helper threads
(ADR 1761, ADR 1762). On a machine where other programs want the cores, the
collector waited for helpers in three places, measured with timers under 4 to
6 busy processes on 4 shared x86-64 cores (379 MB live):

1. in the mark, with the shared stack empty while a helper that holds work
   is not running: up to 12 ms;
2. after the mark and after the sweep, for `H_MIN` to reach 0, that is for
   every helper that woke to say it has left, also one that holds nothing and
   was taken off its core before it could say so: up to 8 ms;
3. after the sweep, for a range a helper holds: up to 6 ms.

They add up. The longest pause was 7 to 10 ms on the idle machine and 27 to
43 ms with four busy processes.

Wait 2 is for nothing: the helper holds no work. The count existed so that a
helper that wakes late cannot touch the mark stack or a sweep range of a
later collection while the collector sets it up.

## Decision

1. A helper no longer counts itself in and out, and the collector does not
   wait for the count on the helper path. Instead a late helper is made
   harmless:
   - `gc_par_work_on` looks at `H_MDONE` under the mark stack's lock before it
     reads the stack; with no mark open it leaves. The shared stack is only
     used without the lock while `H_MDONE` is set (it is set when a mark
     ends, and helpers exist only after a first mark).
   - A mark is opened by clearing `H_MDONE` last, after the roots are cut and
     `H_MBUSY` is cleared; a sweep by clearing `H_GSNEXT` last, after the
     result blocks and `H_GSDONE` are set. So a helper that wakes for a
     collection long past either finds nothing open, or joins the open phase
     as a helper like any other: its work is counted (`H_MBUSY`, `H_GSDONE`)
     and waited for. The pool's `gc_par_mark` and `gc_par_sweep` (a program
     that got tasks later) open in the same order; their own threads still
     count themselves in `H_MIN`.
2. While the collector waits in a mark for a helper that holds work, it keeps
   its core and watches the helpers' stacks (`gch_wait_work`): a working
   helper shares work or ends within microseconds, where a yield on a busy
   machine costs a time slice. When no helper's stack changed for 300 µs of
   unbroken watching, the helpers are not running and the collector yields to
   them. The wait for the last sweep ranges does the same with 2 ms
   (`gch_wait_sweep`).

## Measured

Cloud Linux x86-64, 4 shared cores, `big` (379 MB live, 1,500 frames), longest
pause per run:

| | before | after |
|---|---|---|
| idle machine, 5 runs | 7.2 to 9.5 ms | 6.7 to 11.7 ms (the same within this machine's noise) |
| 4 busy processes, median of 21 and 15 runs | 31.5 ms | 27.4 ms |
| 6 busy processes, 5 runs | 31 to 44 ms | 34 to 45 ms |

The machine is shared and noisy, so only the middle row is a clear gain. With
more busy processes than cores the collector itself loses its core, which no
change to the helpers can mend.

## Rejected alternatives

- **Use fewer helpers after a collection in which they stood still, and try
  more again later** (state per run in the helpers' block, one helper fewer
  per stalled collection, hold of 4 to 64 collections). Built and measured:
  the stall is seen reliably and never on the idle machine, but the frames do
  not get better. With a floor of two or one helper the longest pause is the
  same as before (30 to 34 ms and 27 to 34 ms under 4 busy processes); with
  no floor the collection falls back to one thread and the lazy sweep, and
  the worst frame is 31 to 64 ms against 35 to 39 ms. Dropped.
- **Smaller pieces of work.** A helper that is off its core holds its piece
  for the same time whatever its size.
- **A sleep on a word instead of a yield for the collector.** The helpers
  would have to wake the collector at every hand-back; the short watch gets
  the same with no system call on the fast path.
- **The collector takes over the work of a helper that stands still**
  (the wait that is left, 1 and 3). Needs its own design: the helper's stack
  would have to be taken under a lock the helper also takes at every object
  or batch, and a helper that comes back must not set mark bits or free
  blocks after the pause has ended. Not built.

## Consequences

- On macOS the helpers already ask for the user-interactive class (QoS 33,
  ADR 1761), so they run on the fast cores when the system allows.
- Test: `tests/cases/gc_helpers_then_tasks` (helpers first, then tasks, every
  object checked). Run 50 times with a collection every 15% of growth, half of
  them beside 6 busy processes, 10 times as a low-pause build and 4 times as
  ARM64 under emulation: all right. Not run: macOS, Windows.

## Correction, 2026-12-26

Not waiting for a helper opened two windows before it takes a sweep range, and both freed live objects. `gc_sweep_work` read the heap's top before its claim, so a helper preempted there could sweep a range of the next, larger sweep with the old top; it now reads the top after the claim. `H_GSNEXT` was 0 until the first sweep stored it, so a helper late from the first mark could take a range that the store then gave out again; ranges are now closed (`GS_CHUNKS`) before the first helper starts. Rule: a helper reads nothing that belongs to a sweep before it holds one of its ranges.
