# 1707. `task.worker()`: the pool thread a task runs on

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, ADR 0076); number to be given by the integrator
- **Topic:** 11 — Concurrency
- **Spec rules:** `conc.par.32` ([11-concurrency.md](../spec/11-concurrency.md))

## Context

A server counts every request and looks up shared state for it. With one `Atomic` or one `Mutex` for all
tasks, each core waits for the cache line the other core wrote last. Allium (kksimp/Allium) touched about ten
such words a request: with a 1 KB file its CPU per request grew by a quarter from one server core to two, nginx's
by a tenth. Spreading the words over cells picked at random does not help, since a random cell was
usually written last by another core. The cell has to be picked by the thread, which a program could not ask for.

## Decision

`task.worker() int` (`conc.par.32`, experimental) returns the runtime's thread slot: 0 on the main thread, 1 to
64 on a worker. It costs a read of the stack pointer and a division by a power of two. It has the `io` effect, like
`task.set_threads`, so it can't reach an independent loop or a pure function, where the result would depend on
scheduling (`conc.par.1`).

The runtime follows the same rule for its own words: each thread's running task, held mutexes, text builder, pending
failure and network counters are in 128 bytes of the pool block of their own (`P_SLOT`), and the allocation lock is not
on the cache line of the globals that every call reads.

## Rejected alternatives

- **A counter type in std that spreads itself.** It serves counters only; a cache or a histogram for each thread needs
  the number. It can be written on top of `task.worker()` if more programs want it.
- **Thread-local variables.** Hidden state that two tasks on one worker would share without a sign of it in the
  code.
- **The connection's or task's own number.** Tasks of both cores share a cell as soon as there are more tasks than cells.
