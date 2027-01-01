# 1946. A task that waits for its own parallel loop keeps its thread

- **Status:** Accepted
- **Date:** 2027-01-01
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 11 Concurrency
- **Spec rules:** amends `conc.task.12`
- **Builds on:** [ADR 1516](1516-tasks-park-on-their-worker.md) (parked tasks go on where they parked)

## Context

A task on a pool worker that waits while other tasks are queued gives its thread back, and goes on later on that same
thread only. The end of a parallel loop was such a wait. The compiler splits plain loops on its own, so a task could give its
thread away at a place where the program's text shows no wait. The thread then took a queued task. If that one computed for
ten seconds, the first task was ten seconds late, with other threads idle. If it looked again and again until the first
one was done, the program never ended: about one run in ten of two summing tasks beside two that look.

## Decision

A task that waits for the end of its own parallel loop keeps its thread. The worker counts as blocked meanwhile, so queued tasks get
another thread, up to the pool's limit. It gives the thread back, as before, in two cases: other tasks are parked on this
worker and need it to go on, or a task is queued that the pool can start no thread for. That is what every wait of a
task does with `AIL_PARK=0`, and on Windows.

## Consequences

`tests/stress/conc_loop_wait.ail` ran into its ten seconds in every run with 2, 3, 4 and 8 threads, and now ends in half a second. Tasks that
run parallel loops are as fast as before on 4 processors (1, 4 and 16 tasks, loops of 200,000 and 2,000,000 turns).

**Still so:** any other wait (a channel, `wait`, a mutex, a sleep) gives the thread back, and the task is as late as the task that
took the thread is long. A task that looks again and again for another one's result should sleep between two looks, or wait on a channel.
`AIL_PARK=0` keeps the thread in every wait. When such tasks hold every thread of the pool, the pieces of a loop
find none.

## Rejected alternatives

- **Moving parked tasks to idle threads:** the whole repair, but a task's stack holds addresses of itself; ADR 1516 keeps it to one
  thread for that reason. Left for a decision of its own.
- **The waiting task runs pieces of its loop itself:** the best use of the thread, but a trap in a piece ends what the worker runs, which
  would be the waiting task, not the piece.
- **No split when no thread is idle:** a thread can be taken between the look and the split.
