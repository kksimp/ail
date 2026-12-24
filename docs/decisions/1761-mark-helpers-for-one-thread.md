# 1761. Native: mark helper threads for a program with one thread

- **Status:** Accepted
- **Date:** 2026-12-24
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 23 — Compiler architecture
- **Spec rules:** none (no observable behaviour changes; `AIL_GC_HELPERS` is listed in `mem.tune.1`'s table)
- **Builds on:** [ADR 0944](0944-parallel-gc-marking.md) (parallel marking), [ADR 1540](1540-lazy-sweep.md) (lazy sweep), [ADR 1414](1414-gc-tuning.md) (pause statistics)

## Context

Parallel marking (ADR 0944) borrows the task pool's parked threads. A program
that starts no task has none, so its collector marks alone. A game is such a
program: one thread, a heap of a gigabyte or more. Measured on 4 shared
x86-64 cores, 1.6 GB live with 2 million small structs: every pause is
marking, about 80 ms, while three cores idle.

## Decision

1. A program with one thread (no task runtime, or the pool not started yet)
   gets **mark helpers**: up to 3 threads, and never more than its cores less
   one, that do nothing but help the collector mark (`gc_help.ail`).
2. They are started inside the first collection that finds the heap spanning
   32 MB or more after some pause has lasted 2 ms. A program below either
   never gets a thread: it pays one compare a collection.
3. A helper sleeps on a word of the helpers' block between collections. The
   collector queues the roots, cuts the long ones (`gc_par_cut_roots`), sets
   `GC_REQ` to 2, raises the word and wakes them, marks with them
   (`gc_par_work_on`), restores `GC_REQ` and waits until every helper has
   left (`H_MIN`), as with the pool's threads. A helper that wakes late finds
   the phase over and sleeps again.
4. A helper runs no program code, allocates nothing, holds no heap pointer
   outside a mark and is not counted as a thread of the program: `MULTI`
   stays 0, so allocation keeps the single-thread fast path. (The sweep
   stayed lazy here; [ADR 1762](1762-mark-helpers-sweep.md) gives it to the
   helpers.) Its mark stack is in the helpers' block, 256 bytes from the
   next (the count is written at every object; at 32 bytes apart four
   threads gained 15% where they now gain 49%).
5. Once the pool starts, its parked threads help instead (ADR 0944) and the
   helpers sleep for the rest of the run.
6. `AIL_GC_HELPERS=0` turns them off. `AIL_GC_VERIFY`, the leak report and
   the low-pause collector mark as before.
7. Starting a thread: `clone` on Linux (a 256 KiB stack from `mmap`; the new
   thread enters `worker_main`, which tells a helper by its argument),
   `pthread_create` on macOS at the user-initiated class, `CreateThread` on
   Windows with the index passed through the block.

## Data races (ADR 0025)

As ADR 0944: the shared stack under its spin lock, the busy, done and joined
counts atomic, mark bits only ever set. The program's one thread is the
collector, so no safe code runs during the phase. The helpers' sleep word is
raised before the wake and compared by the helper before it sleeps, so a
wake is not lost.

## Measured

Cloud Linux x86-64, 4 shared cores, `big.ail` (1.6 GB live: 1.2 GB flat
blocks, 2 million structs with a string and a list, a map of 1 million
entries), medians of 11 to 16 collections:

| | mark, one thread | mark, helpers |
|---|---|---|
| idle machine | 80 ms | 41 ms |
| 2 busy processes beside it (longest pause) | 95-126 ms | 64-68 ms |
| 4 busy processes beside it (longest pause) | 144-151 ms | 90-96 ms |

Checked on Linux with helpers running: a normal end, `io.exit`, a trap,
SIGINT, SIGTERM (150 times at random moments), SIGKILL, SIGSTOP then
SIGCONT, `AIL_TIMEOUT_MS` and `AIL_MAX_MEMORY_MB` end or resume the process
as before; on one core (`taskset -c 0`) no helper starts. The signal handler
of `os.signals` only counts and wakes, so it may run on a helper. Every
program of `tests/cases` with an expected output (1,023) gives the same
result with helpers forced on at every collection as without them.

The pool's threads on the same heap: 43 ms. `hello` grows by 432 bytes and
runs the same instructions. Not yet measured on macOS or Windows.

## Rejected alternatives

- **Start the task pool for the collector's sake.** `MULTI` would become 1:
  every allocation leaves the single-thread fast path, loops get stop points
  and the sweep runs inside the pause. The program would pay all the time
  for help it needs during a collection.
- **Helpers from the first collection.** Thread start and three stacks for
  every program, and below 32 MB marking alone is as fast (ADR 0944).
- **As many helpers as cores.** The card's driver and the system need cores
  during a frame, and a helper that is not running while the collector waits
  for it lengthens the pause. Three is the pool's count on the 4-core
  machines measured.
- **Helpers for the low-pause collector too.** Its mark runs in steps beside
  the program; a separate change, measured separately.

## Consequences

A single-threaded program with a large heap of small objects pauses about
half as long on four cores. A process may now have threads it did not
start: a debugger or `ps -L` shows up to three more, asleep outside
collections. ADR 0944's rejection of dedicated collector threads stands for
programs with a pool.
