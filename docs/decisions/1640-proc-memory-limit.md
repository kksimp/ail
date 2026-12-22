# 1640. A memory limit on a child process

- **Status:** Accepted, amended by [1694](1694-memory-limit-windows-job.md) (Windows measures the child's whole job)
- **Date:** 2026-12-19
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** standard library: processes (`std.proc`, ADRs 1213, 1632)
- **Spec rules:** std.proc.22

## Context

Lyric Studio runs its model scripts under a memory guard: on an 8 GB Mac a
model that grows past a few GB swaps the machine to a standstill, so the guard
stops it (SIGTERM, then SIGKILL) and the job reports why. The AIL port wrote
the guard as a task that polls `proc.memory` (ADR 1632). Any program that runs
tools it does not control wants the same thing, as it wants `timeout_ms`.

## Options considered

### Option A — `RunOptions.memory_limit` (chosen)
A bytes field beside `timeout_ms`, watched by the runtime where it already
watches the time limit, failing with a new `ProcKind.OverMemory`.
- Pros: one field; the same shape as the time limit; works for `run_with`
  and `start_with`.
- Cons: checked only while the program waits for or reads the child (as the
  time limit of a `start` child); a new `ProcKind` variant breaks a `match`
  that lists every kind with no `_` arm.

### Option B — a std module with a guard task
- Rejected: needs a task and a channel per child for what is a polling check
  the runtime's wait loops already do.

### Option C — OS limits (`setrlimit`, job objects)
- Rejected: `RLIMIT_AS` counts address space, not memory (it breaks programs
  that reserve large ranges), macOS does not enforce `RLIMIT_RSS`, and a hard
  limit kills without the SIGTERM that lets a tool stop its own children.

## Decision

Option A. The figure is `proc.memory`'s (resident plus swap, the macOS
physical footprint, Windows private bytes), read every 250 ms; the grace
period before SIGKILL is 5 s (Windows ends the child at once, as
`terminate` does there). Only the child is measured, not its descendants.

## Consequences

- Runtime `compiler/rt/native/proc_memlimit.ail`, hooks in the wait loops of
  `proc.ail` and `win.ail`; test `tests/cases/std_proc_memory_limit.ail`.
- Studio's guard keeps only its log lines and summary on top of the option.
