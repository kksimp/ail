# 1953. A thread that writes its log line counts as parked for the collector

- **Status:** Accepted
- **Date:** 2027-01-01
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 13 — Memory management
- **Spec rules:** amends `std.io.3`, `std.io.10`
- **Builds on:** [ADR 1877](1877-card-waits-count-as-parked.md) (waits that count as parked), [ADR 1698](1698-io-flush.md)

## Context

A stop of the collector waits for every thread, and a thread inside a system call can't stop. `io.eprint` writes its line at once. When the
reader of the pipe is slow, or the system holds the write to a file, the thread sleeps in that call, and every other
thread stood still with it. A low-pause program that logs to a pipe read every 50 ms had its main thread held for 98 ms.

## Decision

The write at the end of `io.eprint`, and that of `io.flush`, counts as parked, in a program with more than one thread. What is written lies in the
runtime's own buffer, which the collector does not manage. The thread lets go of the output before it waits for the end of a
stop (`out_done`), so a thread that runs during the stop can write its message.

## Consequences

The same program's main thread is held for 2 ms. An `io.eprint` costs two stores and a look more, beside a system call.

**Not covered:** the write of `print` when its buffer is full, and of what `print` left in the buffer when an `io.eprint` follows: the thread
goes on holding the output then. Writes to files and child processes.

## Rejected alternatives

- **Every write of the runtime:** many run inside a stop (the collector's own messages, out of memory), where the thread would wait for itself.
- **A thread of its own that writes the log:** lines written before a crash would be lost.
