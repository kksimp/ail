# 1698. `io.flush()`, and standard output written out before a wait

- **Status:** Accepted
- **Date:** 2026-12-22
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); issue #2952; not syntax
- **Topic:** 17 — Standard library
- **Spec rules:** [std.io.10, std.io.11](../spec/17-std.md)

## Context

Standard output that is a pipe or a file is buffered until the buffer fills, the program ends, starts a child or reads
standard input. A program that prints one line a second to the program reading its pipe delivered all of them at exit,
and nothing in `std.io` could change that. The same code prints at once in a terminal, so nothing showed the difference.

## Decision

- `io.flush()` writes the buffer out now. It is what a long computation calls after a progress line.
- The runtime also writes it out before a thread waits for something outside the program: a sleep, a child's streams or
  end, the network, `io.input_ready`. Such a wait is a system call already, so one more is cheap, and an empty buffer
  costs one load.
- That automatic write never waits for the buffer's lock: `print` holds it while its argument is evaluated, and the
  argument may be waiting for the very task that is about to sleep. It is skipped then, and inside a `print` of the same
  thread.
- A bare `flush()` is answered with `io.flush` (`expr.name.1`).
- Test: `tests/native/run/io_flush.ail` (a child on a pipe that flushes, sleeps, waits for a child, accepts, and waits
  for a sleeping task).

## Amendment 2026-12-23: `io.eprint` holds the buffer until its line is out

`io.eprint` took the buffer's lock only while it built its line: the switch to standard error before it and the write
after it were outside. A thread that began to wait in between wrote the same line a second time. The lock now covers
all of it. Test: `tests/native/run/eprint_tasks.ail` (four tasks that write lines while four others sleep; before, up
to 3% of the lines came out twice or joined to another).

## Rejected alternatives

- **Write every line at once on a pipe.** One system call a line; a filter that prints millions of lines would be many
  times slower.
- **Only `io.flush()`.** A server's "listening on" line would still sit in the buffer while it accepts, and a program's
  author sees nothing wrong in a terminal.
- **Only the write before a wait.** A program that computes for a minute after a progress line never waits.
- **Write out before a channel or task wait too.** Those are frequent and usually short: a consumer that prints what it
  receives would make a system call for each item.
- **A timer that writes the buffer out.** It needs a thread in every program that prints.
