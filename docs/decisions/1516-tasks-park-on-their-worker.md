# 1516. A sleeping task gives its worker back; its stack is copied out and back on the same worker (opt-in until slice B)

- **Status:** Accepted
- **Date:** 2026-12-04
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the mechanism was approved by the
  coordinator for kksimp/ail#2224 with the conditions below
- **Topic:** 11 Concurrency
- **Spec rules:** [conc.task.12](../spec/11-concurrency.md)
- **Issue:** kksimp/ail#2224 (slice A of the design note `g4-runtime-scale/2224-netpoll-design.md`)

## Context

Tasks run one to one on pool workers, and at most `MAXW` (64) workers exist. A task blocked in `time.sleep_ms`, a
network wait or a channel holds its worker for the whole wait, so 10,000 tasks that each sleep 50 ms three times took
23.6 s on an x86-64 Linux container with 4 cores. #2224 asks for one task per connection to scale to 10,000
connections with no API change. This first slice parks tasks in sleeps; network waits follow (slice B).

The runtime derives "which thread am I" from the stack pointer in many places, several inlined for speed
(`worker_index`, `failed`, the allocator's thread caches, the code generators' stack check slow path). Giving each
task its own stack would change all of them.

## Decision

1. **Context kernels.** `rt.ctx_save(buf)`, `rt.ctx_jump(buf, v)` and `rt.ctx_start(sp, f, arg)`
   (`compiler/x64/ctx_kernels.ail`, `compiler/a64/ctx_kernels.ail`) save and restore the stack pointer, return
   address and every register the AIL convention keeps across a call, as `setjmp`/`longjmp` do, and start a function
   on a given stack.
2. **Tasks run from a fixed base.** A pool worker runs each task from a base 64 KiB below its stack top
   (`park.ail` `PARK_GAP`), under the worker loop's frames. The part of the stack a task owns is
   `[its stack pointer, base)`.
3. **Park.** A task that sleeps on a pool worker allocates one heap block (`KIND_ENV`, so the collector scans every
   word of it), saves its context in it, copies its live stack into it and jumps back to the worker loop, which runs
   other tasks from the same base. The block goes on the worker's list of sleepers, in order of waking.
4. **Resume on the same worker.** Between tasks, and when its wait for work times out at the first sleeper's time,
   the worker takes a sleeper that is due, copies its stack back to the same addresses and jumps into it. Pointers
   into the stack, `sp`-derived identity, thread caches and stack checks stay valid unchanged.
5. **A blocked task can't strand sleepers.** A task that blocks in `prog_wait` (channel, `wait`, mutex, parallel
   loop) on a worker that holds sleepers waits only until the first sleeper is due, then parks too, until its word
   changes; the worker looks at such words between tasks and at most every `PARK_POLL_MS` (1 ms) while idle.
6. **Where a task keeps its worker.** Holding a mutex (the held list and mutex ownership are the thread's, so a task
   run meanwhile would look like the owner), in a deterministic run (the scheduler owns the order, conc.sched.3),
   the main thread, spare workers, and on Windows (its contexts must also save the upper halves of xmm6-xmm15 and its
   thread block's stack bounds; to do with slice E).

7. **Off by default for now.** The gate found the case the design note's slice order expects: a task blocked in a
   network or process read (`net_poll`, a child's output) can't park yet, and on a worker that holds sleepers it
   holds them too, without limit (`ail run`'s attach server and `app.run_with`'s pump hung
   `tests/cases/attach_run_with`). So this slice parks only with `AIL_PARK=1`, read once when the pool first runs a
   task; slice B makes those waits park and turns it on. The gate runs `tests/native/threads1/task_park.ail` with it
   on (suite `limits` of nativex).

The coordinator's conditions:

- **The collector sees parked stacks.** Each parked block is a heap object of a scanned kind reachable from the
  per-worker park block, whose address is in a pool word (`P_PARKB`) inside the part of the pool the collector
  already scans (`gc_scan_threads`); nothing else is needed. Tested with 10,000 tasks, up to 5,000
  parked at once, with `AIL_GC_VERIFY=1` and `AIL_GC_GOAL_MB=1`, ten runs each.
- **Nothing outside a parked task points into its stack.** The runtime parks only where none does: in a sleep or a
  `prog_wait`, holding no lock. The per-thread text builder holds no partial text across a call
  (`fmt.ail`, holes are evaluated before `sb_begin`), and the error slot is read right after the call that sets it.
- **No migration** is a known limit: a parked task goes on only on the worker that parked it. If one worker ends up
  with most sleepers while others are idle, its sleepers wait for it; a follow-up note goes on #2224 if a benchmark
  shows that.
- **Cost** (x86-64 Linux container, 4 cores): one heap block of the task's live stack plus 312 bytes per parked
  task, and one copy each way. Slice B measures park and resume at 10,000 connections next to Allium's rows.

| Program | Before | After |
|---|---:|---:|
| 10,000 tasks, each `sleep_ms(50)` three times with a recursion of 0 to 6 frames | 23.6 s | 0.24 s |
| 10,000 tasks, each `sleep_ms(1000)` once | (64 at a time) | 1.12 s, 39 MB peak RSS |

## Rejected alternatives

- **A stack per task** (the design note's first version): every `sp`-derived identity check, the allocator's inline
  thread caches and the stack checks would have to change, and a stack reservation per task costs address space.
  The copy costs one `memcpy` of a few hundred bytes to a few KB per park, which a sleep or a network wait dwarfs.
- **Migrating parked tasks to any worker:** the copied stack holds absolute addresses into the worker's stack slot,
  so it can only go back to the same addresses, which another worker's thread does not own.
- **Parking with mutexes held,** saving the held list with the task: ownership is the thread id, so a task run on
  the worker meanwhile would take the mutex as its own (`mutex_hold` "already mine").
- **Waking word-parked tasks from `futex_wake`:** it would cost every wake a look at the park lists. Polling only runs
  while a worker has a task parked on a word, which needs a blocked task on a worker with sleepers.
- **Parking inside `futex_wait` everywhere:** runtime locks (allocation, output, the pool) wait there, and parking
  allocates; only `prog_wait`, which holds no runtime lock, parks.
- **A global slot for the park block** (first version, slot 76): a runtime built by a seed from before the slot lays
  out the program's globals there, so the seed-built CLI (`ail.ps1`, stage 1 of `./ail` and of a seed cut) would
  read and write a program global as the park block. The pool word needs no seed.
