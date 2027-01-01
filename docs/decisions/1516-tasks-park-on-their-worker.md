# 1516. A sleeping task gives its worker back; its stack is copied out and back on the same worker (and in descriptor waits, on by default)

- **Status:** Accepted
- **Date:** 2026-12-04
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the mechanism was approved by the
  coordinator for kksimp/ail#2224 with the conditions below
- **Topic:** 11 Concurrency
- **Spec rules:** [conc.task.12, conc.task.13](../spec/11-concurrency.md)
- **Issue:** kksimp/ail#2224 (slices A and B of the design note `g4-runtime-scale/2224-netpoll-design.md`)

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

7. **Off by default at first** (replaced by the 2026-12-04 amendment below). The gate found the case the design note's slice order expects: a task blocked in a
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

## Amendment 2026-12-04: descriptor and timed waits park; on by default (slice B)

1. **A readiness set per worker.** A worker that parks a task on descriptors makes an epoll set (Linux) or a kqueue
   (macOS) the first time, with a kick descriptor in it (an `eventfd` on Linux, an `EVFILT_USER` event on macOS).
   Descriptors are added one-shot with a tag, an index into the worker's tag table, so no parked block's address is
   stored in the kernel and the collector sees every block through the pool word alone.
2. **What parks on descriptors** (conc.task.13): the blocked network waits (`net_poll_blocked`, the server's
   `serve_poll_blocked`, `ready.ail`'s set wait, `net.relay`'s two-socket wait), a child's output and input (`proc.ail`) and standard input. Each
   asks `park_poll(fds, n, ms)` first; where it can't park (point 6 above) it gets `PARK_NO` and blocks as before.
   A resumed task always polls again, so a spurious wake costs one `poll`. A second task waiting on a descriptor
   another task on the same worker is parked on (`http.run`'s workers on one listener) can't register it again; it
   parks as a sleep and polls again, 1 ms at first, doubling to 16 ms. Blocking there instead held the worker, and
   tasks parked on it, until a connection came (`std_net_keepalive_tasks` hung, 2026-12-05).
3. **Timed words.** `recv_for`, a timed `select` and HTTP/2's nap park on their word with a time limit
   (`park_futex_for`), waking when the word changes or at the limit.
4. **Waking an idle worker.** A worker with descriptor-parked tasks and nothing to run waits in its set instead of the
   pool's futex, until its first sleeper is due. New work kicks it: `park_kick` after the pool's `futex_wake`, and for
   every worker when the pool grows.
5. **On by default.** `AIL_PARK=0` turns parking off, read once when the pool first runs a task. Windows, a
   deterministic run, the main thread and a task holding a mutex still keep their thread.
6. **Listen backlog 4096.** `net.listen` asked for a backlog of 128; a burst of connections overflowed it and each
   dropped SYN waited a second to retry. It asks for 4096, which the kernel caps (`somaxconn`).

7. **Locks held across a wait.** TLS's and HTTP/2's write locks and a child's input lock may be held across a
   network or child wait. While a task holds one it keeps its worker (`park_hold`): parked, it could resume only on
   that worker, and a task run there meanwhile that waits for the same lock would hold the worker for good (the gate
   found this in `net_h2_mux`). Waiting for those write locks, for another task's dial to the same origin, for a
   signal or (macOS) a file-watch event parks on the word instead of sleeping in slices.

Known limits: no migration (above); a file watch on Linux keeps its thread in 100 ms slices; Windows does not park
(slice E; opt-in since the 2026-12-09 amendment below).

`tools/native-net/park/run.sh 10000` (x86-64 Linux container, 4 cores, one task per connection, a Python asyncio
client on the same machine; parking off is the behaviour before slice B):

| Row | Parking off (`AIL_PARK=0`) | Parking on (default) |
|---|---|---|
| 10,000 keep-alive connections, one request each a second for 10 s | 630 of 100,000 answered (64 workers held) | all 100,000; p50 0.31 ms, p99 18.8 ms; 175 MB RSS, 17.8 KB per connection |
| 64 clients in a loop for 5 s, no slowloris | 25,300 requests/s, p99 3.6 ms | 35,200 requests/s, p99 3.2 ms |
| The same beside 1,000 slowloris clients | 0 answered | 34,700 requests/s, p99 3.5 ms |
| 5,000 requests proxied to an upstream that answers after 1 s | 0 answered | all done in 1.18 s (p50 1.13 s); 5.4 s with the old backlog of 128 |

Park and resume (`tools/native-net/park/cost.ail`, one worker, 1,000 tasks sleeping 1 ms 100 times, 9 frames deep):
0.45 µs of CPU per park and resume. Parallel programs that never park are unchanged: medians of 15 interleaved runs
of `tools/perfbench/parallel` and `pool` with parking on and off differ by -2.8% to +2.4%, within run-to-run noise
(parsum 129 and 127 ms, autopar 129 and 131 ms, mandelbrot 47 and 48 ms, spawn 946 and 961 ms).

Rejected for slice B:

- **Keeping parking opt-in:** a server with one task per connection would stop at 64 waiting connections unless its
  user knew the variable.
- **One poller thread for every worker** (Go's netpoller): it would hand ready tasks to other workers, which needs
  migration, or feed a queue per worker, one more thread hop per wake.
- **Registration kept for a descriptor's life (edge-triggered):** fewer `epoll_ctl` calls, but the runtime would need
  to learn when a descriptor closes; one-shot registration needs no hook in `close`.
- **The parked block's address as the event's data:** the kernel would hold the only reference while the block sits
  in no list, and the collector can't see kernel memory.

## Amendment 2026-12-09: waiters take turns, and a parked waiter is not a blocked thread (kksimp/ail#2495)

A keep-alive server with one task per connection and one short `with` on a shared `Mutex` per request
(kksimp/ail#2495; 400 connections, 2 workers on 2 cores, `h2load --h1` on 2 others) served some connections thousands
of requests a second and others none, with requests waiting up to 4 s, and its pool grew to 63 threads. Three causes:

1. **A parked waiter still counted as a blocked thread.** `mutex_enter`, the channel waits, `wait` and parallel
   loops call `wait_enter` before `prog_wait`, which tells the pool a thread is blocked and starts another while
   tasks are queued. When the task then parked, its worker went on running tasks while still counted as blocked.
   `park_futex` now takes the count back while the task is parked (`wait_park`).
2. **Words came last and newest first.** `park_take` resumed a worker's descriptor-ready tasks before any task whose
   word changed, and a busy server always has some, so a task waiting for a released mutex waited behind them for
   seconds; among the word waiters the newest went first. The word list is now oldest first (`PW_WTAIL`), and a
   worker looks at it at least every 50 µs (`PARK_WORDS_NS`) while descriptors are ready.
3. **A lone waiter held its thread.** A task waiting on a word with nothing else parked on its worker slept on the
   thread, and the pool started another thread for the queued tasks; it now parks while tasks are queued.

An idle worker that holds tasks parked on words looked at them only every millisecond (`PARK_POLL_MS`); `futex_wake`
on any word now wakes such workers (`park_words_wake`, counted in `PK_WORDS` and `PK_WIDLE`), so a hand-off costs a
wake.

Measured on the reproducer (x86-64 Linux container, 5-second runs, before and after): worst request 0.7-4.4 s and
17-190 ms; slowest connection 0-85 and 120-320 requests/s; 3-63 and 3-6 threads; 106,000-136,000 and 113,000-153,000
requests/s. Parallel HTTP/2 (`h2load -c 8 -m 100`, h2c, 2 workers): the same 5,600-6,100 requests/s on 7-9 threads
instead of 65. The same server without the mutex is unchanged.

Rejected: **spinning a few microseconds before a mutex waiter parks** (kksimp/ail#2428 point 1): with the three
fixes, spinning for up to 5 µs made the reproducer worse (worst request 0.2-0.9 s instead of 14-22 ms, up to 7
threads), since a holder can be the thread the spinner keeps off its core. **Waking the waiter's own worker only:**
a word does not say which worker's task waits on it, and finding out costs a scan of every worker's list.

**Follow-up (2026-12-10): the cap and the low-pause mark.** With cause 3 fixed, a task in a parallel loop's wait
parks while its chunks are queued, and the pool, which started a thread when it was counted blocked, is one thread
over its cap until a thread sleeps. During a low-pause mark an idle worker helped the mark instead of sleeping and
stayed counted running, so every worker spun on the pool lock past the cap and none took the queued chunk:
`par_task_leak` with `--gc low-pause` and `AIL_GC_GROWTH=25` hung in every run on 4 cores. A worker the cap holds back
from a queued task now sleeps counted idle; only a worker with an empty queue helps the mark. 260 of 260 runs pass.

## Amendment 2026-12-09: Windows parks with `AIL_PARK=1` (kksimp/ail#2423)

A Windows server held a thread per task blocked in `accept` or a read, and the pool stops at 64, so Allium's
Windows run wedged a second after start. Tasks now park on Windows too, opt-in with `AIL_PARK=1` until the Windows
gate has run with it; then it becomes the default as on Linux and macOS.

1. **Contexts keep all of xmm6-xmm15.** The x86-64 context saves the 16 bytes of each (bytes 80-239), which Win64
   keeps across a call; on Linux it costs nothing measurable.
2. **The stack is committed down to the base.** Windows commits a thread's stack as it grows through a guard page, and
   a task run from the base (64 KB below the worker's top) would skip pages; the worker touches every page from its
   stack pointer down to the base, in order, when it first runs a task from the base.
3. **Readiness through the completion port.** A worker's readiness set is the Windows set of ADR 1009 (`IOCTL_AFD_POLL`
   on a port). A parked task owns its poll request (`wrdy_arm_owned`, never freed by a report) and gives it back when
   it goes on (`wrdy_release`: freed, or cancelled and freed when the cancel comes through the port), so a request
   is never freed while the driver may still write it. A kick is a completion posted to the port with no request.
4. **Only a socket's readability parks.** The driver answers for readability and a listener's next connection; a write
   wait, a wait on several descriptors, a pipe or standard input keep the thread as before (`park_win_poll_ok`).

Test: `net_idle_reads_park` (150 tasks reading 150 sockets at once; with `AIL_PARK=0` it hangs, as Windows did).
On a Windows 11 PC (2026-12-10, `AIL_PARK=1`) it takes 596 ms, and `task_sleep_parks`, `net_serve`, `net_tcp_big`,
`http2_parallel`, `http2_parallel_window` and `gc_park_regs` pass in both modes.

## Amendment 2026-12-10: a socket stays in its worker's readiness set between waits (kksimp/ail#2428)

Decided by: AI (delegated, ADR 0076).

On Linux every parked wait on a descriptor added it to the worker's epoll set and deleted it when the task went on:
two `epoll_ctl` calls per wait, 12% of a keep-alive reverse proxy's CPU (`perf`, two workers, 256 connections). Now
a wait on one descriptor that the set reported leaves it there: its `EPOLLONESHOT` registration is spent, so it is
disabled, not deleted (`park_disarm`, mark 2 in the worker's descriptor bytes). The next wait on it re-arms it with
one `EPOLL_CTL_MOD`, which also reports it at once if it is ready. A closed descriptor leaves the set by itself; when
its number is reused the `MOD` fails with `ENOENT` and the wait adds it. A wait that timed out or watched several
descriptors still deletes them, so a disabled registration is the only kind left behind. On macOS the one-shot event
is already gone after it fires, so the delete is skipped. `epoll_ctl` drops to 5% of the proxy's CPU, and its
throughput rises about 11% (three interleaved runs each, 72k to 80k requests a second). Test: `net_park_fd_reuse`.

Rejected: **edge-triggered registration once per descriptor** (as nginx does). It needs no call per wait, but each
descriptor then needs a record of readiness that arrived while no task waited, kept and cleared with the
descriptor's life; the `MOD` keeps the one-shot model and its tags unchanged.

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

## Amendment 2026-12-10: a cancel ends a parked socket wait (kksimp/ail#2525)

A task parked on a descriptor records its worker in `T_BLK` (low bit set). `task_cancel` pokes that worker; the worker readies the cancelled task, and `park_poll` returns `PARK_CANCELLED`, which a socket read or write reports as kind `closed`. A thread that waits in plain `poll` (not parked: no pool worker, deterministic schedule, Windows without `AIL_PARK=1`) still waits for its time. Rejected: a slice timer that wakes every parked task to look (a wake per task per slice, for a rare event).

## Amendment 2026-12-21 (Windows): a wait that can't park shares its worker

Decided by: AI (delegated, ADR 0076).

With `AIL_PARK=1` the case `std_attach_listen` hung on Windows. A task parked in `accept` can go on only on the worker
that parked it. That worker then took the task that reads the host program's output, and a pipe wait kept the thread
for as long as the child ran. The child was waiting for what the accepted connection would have brought.

The rule since is that no wait keeps a thread that has other tasks to look after. A pipe, a process, a connect, a
signal or folder watch and an `http.run` readiness set can't be watched by a worker's set on Windows, so those waits
look, park for 1 to 16 ms, and look again (`park_turn`); writes and waits on several sockets do the same in
`park_poll`. A task alone on its worker still waits as before, holding the thread, at no cost. A console read keeps
the thread, since a console can't say whether a whole line is there. Test: `tests/native/run/park_child_pipe`.

Rejected: **a thread for each such wait** (`RegisterWaitForSingleObject` or our own), which brings back the
thread per blocked task; **overlapped pipe reads on the worker's port**, the better answer for latency, but the child's
pipe ends must then be named pipes opened for overlapped use, a larger change to `win_launch`.

## Amendment 2026-12-21: a wait that parks leaves the pool alone (kksimp/ail#2560)

Decided by: AI (delegated, ADR 0076).

A task waiting on a channel, `select`, mutex or task took the pool's one lock four times per wait: `wait_enter`
counted its worker blocked and, with a task queued, woke or started another worker; the park took the count back,
and the resume did both again. A worker whose task parks is not blocked: it runs the queued task itself.

1. **Only a kept thread counts.** `wait_enter` and `wait_leave` now sit in `park.ail` around the sleep of a task that
   keeps its thread (`park_keep`). A wait that parks takes no pool lock and wakes no worker. Timed waits
   (`recv_for`, a timed `select`, HTTP/2 stream waits) follow the same rule; they used to count as blocked while
   parked, so the pool started threads for them.
2. **A queued task gets a turn.** The worker those waits used to wake also kept the queue moving. A worker now takes a
   queued task after 64 parked tasks in a row (`PARK_TURNS`); without that, tasks that keep waking each other
   would hold a queued one back for good. Test: `tests/native/threads1/task_park_queue`.
   With `AIL_PARK=0` and one worker that can still happen, as it did before this change.
3. **No wake is slept through.** A worker looks at its wake ring once more after it says it is about to sleep. A
   wake in between found it awake, poked nobody, and waited for the 1 ms look.
4. **One system call less.** A channel, `select` or mutex waiter's word has one waiter; when that task is parked its
   worker has been told, so `futex_wake_one` skips the `futex` call.

Rejected: **counting without waking** (keep the four lock holds, drop the wake), which keeps the contended lock;
**a turn for the queue after every resumed task**, which starts new work before old work is done and grows
the number of open tasks under load; **skipping the call in every `futex_wake(a, 1)`**, since a lock word may have a
parked waiter and a sleeping thread, and the thread must not wait behind a busy worker.

## Amendment 2026-12-22: looking through the word list takes at most 1/16 of the time

Decided by: AI (delegated, ADR 0076).

A worker looks through all its tasks parked on words every millisecond, for a change no wake reported or a time that is
up. With thousands parked, each look is a cache miss a task: 5% of the CPU of Allium's HTTP/2 bench row. The next look
now also waits until 15 times as long as the last one took has passed. Woken tasks come through the ring at once, as
before; what can come later is the end of a timed wait on a word, by about 15 times the look, on a busy worker that
holds many tasks.

Rejected: a second list ordered by time, which every timed wait would pay for to spare a rare delay.

## Amendment 2026-12-23: a short wait among long ones finds its place at once

A worker's time list is in order of waking, and a wait that did not belong at its end looked for its place from the
first task. A server whose waits have two timeouts (a proxy: idle clients, and backends that answer sooner or fail)
passed every shorter wait to put in one more. Allium's proxy row on 2 cloud cores spent 2% of its CPU in `park_insert`
with 256 connections, 10% with 2,000 and 23% with 6,000.

A worker now keeps `PARK_HINTS` (3) hints: tasks in the middle of its list, each the last one put there for some
timeout. The look starts from the hint with the latest time that is not past the new one. A hint that leaves the list
gives its place to the task before it. With 6,000 connections the row went from 17,000 to
24,200 requests/s (two alternating runs each) and from 117 to 80 µs of CPU a request; with 256 nothing measurable changed.

Rejected: a heap or a timer wheel. Both make leaving the list, which nearly every wait does long before its time, cost
more than two pointer writes, or need a tick; the list is right once its place is found. One list per timeout: the
number of different timeouts has no bound, and `park_take` and `park_wait_ms` would look at each list's head.

## Amendment 2026-12-23 (Windows): a write wait is taken in slices (kksimp/ail#2996)

Decided by: AI (delegated, ADR 0076).

With `AIL_PARK=1`, `net_h2_mux` failed on one Windows host (ail-win) in most runs: every request timed out. A trace
showed the client's `WSAPoll` for writability waiting out its whole 30 s although the server had read every byte.
The writer held the TLS write lock, so it kept its worker, and the task parked on that worker to read the replies
never ran. Why that one long `WSAPoll` does not wake is not known. It has not failed with parking off, where no
poll request of the readiness set is pending on the socket.

`wnet_poll` now takes a wait that includes writing in slices of 1 ms doubling to 50 ms. On ail-win the unfixed test
was wrong in 2 of 3 runs, and the fixed one in 0 of 951 (30 minutes). The cost is at most 20 wakes a second for a
thread blocked on a write. Rejected: **`select` in place of `WSAPoll`**, not shown to behave differently;
**slicing every wait**, since no read wait has been seen to miss.

## Amendment 2026-12-23: a last-resort park when parking is off

With parking off (Windows without `AIL_PARK=1`, or `AIL_PARK=0`) a nested `TaskGroup` tree hung for good once 64
tasks waited for their children: every pool thread was kept by a waiting parent, and no thread could start a child.

Tasks now run from the worker's base whether or not parking is on, and with parking off a task parks only when a task
is queued and the pool can start no thread for it, or while its worker already holds parked tasks. A thread kept in a
wait looks every 10 ms whether that has come about.

Rejected: **running the awaited child on the waiting task's stack**, since a trap in the child would unwind the parent;
**more than 64 threads**, which moves the limit and doesn't remove it; **turning parking on by default on Windows as
the only fix**, which leaves `AIL_PARK=0` hanging and is a separate choice about speed.

Decided by: AI (delegated, ADR 0076).

## Amendment 2026-12-23: a mutex holder that waits parks

Point 6 kept a mutex holder on its thread. A holder that waited for a task parked on that same worker hung for good,
reported as a false deadlock (`tests/cases/conc_mutex.ail` under the free schedule, since parking came in).

A holder that waits now parks when its worker has parked tasks, or a queued task has no thread. Its held list goes
with it, and a mutex's owner is the task, not the thread. A holder that sleeps still keeps its worker.

Rejected: **starting more threads**, since a parked task resumes only on its own worker; **never parking a task on a
worker while a holder runs there**, which can't be known when the other task parks first.

Decided by: AI (delegated, ADR 0076).

## Amendment 2026-12-24: an idle worker's look at its words backs off (kksimp/ail#3208)

Decided by: AI (delegated, ADR 0076).

An idle worker with tasks parked on words woke every millisecond for as long as they waited, so a program doing
nothing never slept (2,375 futex calls in 3 seconds with four tasks on one empty channel). Since a wake reaches the
worker through its ring at once, the look is only for a change no wake reported: the sleep now doubles from 1 ms to
100 ms (`PARK_POLL_MAX_MS`), starts again at 1 ms when a task parks or leaves the word list, and never passes the
time of the earliest timed wait (`PW_WDUE`). An efficiency or held worker sleeps on a word a wake does not change, so
it keeps the 1 ms look. `park_words_wake` also advances the queue's word before `futex_wake`, so a worker that has
checked its ring and not yet slept does not sleep through the wake.

Rejected: **no timed look at all**, since a change that reports no wake would then hang the task for good rather than
delay it; **a longer cap**, for little gain: at 100 ms a worker wakes ten times a second.

## Amendment 2026-12-23: a worker with network waits leaves new tasks to others

A task parked on a descriptor stayed stranded while its worker ran a queued task that computed without pause, even with
other threads free: a server answered nothing for as long as the computation took. A worker with such a task now
leaves a queued task to an idle worker without one, or starts a thread while the pool is below its target.

Not covered, since a parked task resumes only on its own worker (conc.task.12): a computation that is already on the
worker (one of its own tasks resumed there), and one taken while no other thread was free. Those need either moving a
parked task to another worker, which changes conc.task.12, or interrupting computing code at its safepoints.

Decided by: AI (delegated, ADR 0076).

## Amendment 2026-12-26: tasks queued together wake as many workers

Decided by: AI (delegated, ADR 0076).

A worker that took a task did not look at the tasks behind it, so two holes left them waiting for that task to end or
wait although a thread was free:

1. A worker with network waits hands a queued task to an idle one (amendment 2026-12-23) and sleeps. A second task
   queued before the idle worker had taken the first was handed to that same worker.
2. Tasks queued in a burst each woke the one idle worker, and none started a thread, since one was idle.

In a loop that starts two tasks which wait for each other, beside a task waiting on a socket, 38% of the pairs ran one
after the other. A server's long-lived tasks then share a thread for good, since a task stays on the worker where it
first parks. Now a worker that takes a task while more are queued than workers are looking wakes one more: the kick of
an idle worker, or a new thread while the pool is below its target. That worker does the same, so a burst spreads one
wake at a time. The check is a few loads under the lock the worker already holds. It leaves out the runners of a
parallel region, which wakes as many workers as it needs and no more (conc.par.22).

**The main thread keeps its core (2026-12-29).** The new thread is started only while fewer than the target less one run,
since the main thread is one of the target's threads, as for a region (#2660). Up to the target it was one more than the
cores while the main thread was awake. Beside ten tasks that take big blocks of `int` on 4 cores, a loop of 60 frames a
second then had its middle frame at 24-26 ms and the slowest 1% at 48-53, against 4-9 and 12-29 without this amendment;
now 7 and 11-13. While the main thread waits it is counted as blocked, so all cores are used. A spawn that finds no idle
worker still starts one up to the target, as before.

Rejected: **waking `qlen` workers from every spawn**, a wake too many for each task of a burst that one worker clears
at once; **counting the hand-offs on their way**, a second count to keep right that covers only the first hole.

## Amendment 2026-12-30: which idle worker is free

A worker that goes idle with tasks parked on descriptors is counted where it is counted idle, under the pool's lock
(`PK_IOIDLE`), and a queued task is left only to the other idle workers. The hand-over wakes a sleeper on the queue's
word and no readiness set. Test: `task_park_net` under `strace` with 24 workers (suite `misc`).

## Amendment 2026-12-30 (Windows): a write to a child's input takes what fits

A write to the pipe of a child's input waited in `WriteFile` while the pipe was full, keeping the thread, also with
`AIL_PARK=1`: with one thread, a server task the child was waiting for never ran. The parent's end of the pipe is now
in no-wait mode (`PIPE_NOWAIT`), so a full pipe takes nothing, and the writer reads the child's output and parks for 1
to 16 ms before it looks again, as it does after `EAGAIN` elsewhere. `proc.run` writes its
input the same way, beside its reads, so a child that answers before it has read more than 16 MiB of input no longer
stops both, and the time limit holds while the input waits. Tests: `tests/native/run/proc_stdin_unread` and
`proc_run_big_input`.

Rejected: **named pipes with overlapped writes**, the better answer for latency, and a larger change to `win_launch`
(ADR 1516, 2026-12-21).

## Amendment 2026-12-30: a cancel and a close wake a socket read however it waits

A socket wait that keeps its thread (`AIL_PARK=0`, Windows without `AIL_PARK=1`, a mutex held) did not look for a
cancel, so a cancelled read waited out its timeout (30 s by default), against conc.cancel.2. It waits in 100 ms
slices now and looks between them, so a cancel ends it within a slice.

With `AIL_PARK=1` on Windows, `close` did not wake a task parked in a read of the connection: the readiness request
ends with `AFD_POLL_LOCAL_CLOSE`, and that result was dropped for a parked task's request too. It is reported now,
and the read fails with `closed`.

Rejected: **wake the thread at once** from `cancel`: it needs a second descriptor in every such wait and a
per-thread wake object on Windows, for at most 100 ms on a path that is not the default on Linux and macOS.

Decided by: AI (delegated, ADR 0076).

## Amendment 2027-01-01: a close that comes as a wait begins

Two waits on a connection did not see a close from another task and ended only at the connection's time limit (#3547,
std.net.12). A read that had just emptied the socket waits before it reads again; when the close came first, it waited
on descriptor -1, which `poll` passes over. It fails with `closed` now. And a task could mark its descriptor as waited
on after `net_close` had looked for marks, so `close` took the readiness event away with the descriptor. After it marks,
the task now reads the handle's descriptor word again and does not park when it changed; `net_close` writes the word
before it looks for marks, so one of the two sees the other.

The second was shown with delays put into `park_now` and `net_close`: 50 of 50 waits were missed without the look,
none with it.

Rejected: **keeping the descriptor open until every task that read its number is done**, a count on every read and write.

Decided by: AI (delegated, ADR 0076).

## Amendment 2026-12-26: small sends of one worker can go out together (`c.group_writes`)

Decided by: AI (delegated, ADR 0076).

In a proxy with 256 connections a request costs two small sends, and about half of each send is the kernel waking the
peer's thread: the peer handles the bytes and sleeps again before the worker's next task sends. After
`c.group_writes(true)`, a write of up to 4 KiB (`PARK_SEND_MAX`) by a task whose worker has other ready tasks parks the
task first. It goes on, and sends, once those have run, so the worker's sends follow each other closely and one wake
serves several.

Two server cores, 256 connections, cloud Linux x86-64, medians of five runs in turn (2027-01-01):

| | Off | On |
|---|---:|---:|
| Allium's proxy before nginx: requests a second | 52,400 | 68,600 |
| the same: processor time a request | 38.0 us | 28.6 us |
| a relay that hashes 16 KB a request: requests a second | 57,900 | 71,900 |
| the same with 4 KB | 91,400 | 106,000 |
| the same with no work of its own | 115,000 | 122,000 (within noise) |

The gain is the peer's saved wakes, so there is none when the peer never sleeps: the relay with no work spent up to 8%
more processor time a request on a faster host.

The write itself is unchanged: it still sends, and reports its error, before it returns. The task gives way before the
connection's descriptor is read, so a connection closed meanwhile reads as `closed`. A task that has already run 100
microseconds in its turn sends at once, since the tasks beside it are likely as long. Once the first waiting send has
waited 500 microseconds, all of them go before the ready tasks, oldest first, and a task that writes in a loop gives way
to them, however long its turn. The descriptors are looked at again after each round of waiting sends, so tasks that
write to each other without end hold nobody up.

**Why a connection has to ask for it.** A task that gives way can't know how long the next one will run, and a worker
can't take its turn back. With 400 tasks that each write once beside one that hashes for 0.4 seconds, a reply waited up
to 0.5 seconds for that task, where it had left within 3 milliseconds before. If the next task blocks its thread until
the held reply is answered, neither goes on. A server whose handlers all run for microseconds has neither case, and only
its author knows that. With the option off, which is the default, a write does what it did before.

Rejected: **doing it for every small write**, for the reason above (the first form of this change); **letting another
thread send what has waited too long**, which would bound the wait, but needs a thread that wakes every 500 microseconds
while a server is busy, and a close on another task would have to take the send back from it first; **keeping the bytes
and sending them later**, about 5% faster still, but a write would report success before it was sent, and every close,
shutdown, file send and read would have to flush first.
