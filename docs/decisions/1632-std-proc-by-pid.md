# 1632. Signals and memory of a process by its id

- **Status:** Accepted
- **Date:** 2026-12-19
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** standard library: processes (`std.proc`, ADRs 0424-0425, 1213)
- **Spec rules:** std.proc.18, std.proc.19, std.proc.20, std.proc.21

## Context

Lyric Studio, ported to AIL, runs its model scripts under a memory guard and
cancels jobs from the window. The scripts trap `SIGTERM` to stop their own
model processes, so a cancel must send `SIGTERM` first and `SIGKILL` only
after a grace period; the guard polls the child's memory (the macOS physical
footprint, the figure Activity Monitor shows) and stops it past a limit. A
`Child` is unique and stays with the task that waits for it, so the cancel
and the guard act on its id from other tasks. `std.proc` had only
`kill(move c)` (`SIGKILL`), and the app reached `kill(2)` and
`proc_pid_rusage` through `extern c` in an `unsafe` package.

## Options considered

### Option A — four functions on a process id (chosen)
`terminate(pid)`, `kill_pid(pid)`, `alive(pid)`, `memory(pid) int?`.
- Pros: work from any task, on any process the program knows the id of
  (`Child.pid`, `start_detached`); small; no `unsafe` in apps.
- Cons: an id can be reused once a process is reaped; the same holds for
  `kill(1)`, and a supervisor signals only children it has not yet waited.

### Option B — methods on `Child`
- Rejected: a `Child` can't be shared between tasks (`own.uniq.1`), which is
  exactly where a cancel or a guard runs.

### Option C — a general `signal(pid, name)`
- Rejected for now: the only signals programs asked for are TERM and KILL,
  and Windows has neither; two named calls say what happens on each system.

## Decision

Option A. `memory` is resident plus swap on Linux (`VmRSS` + `VmSwap`), the
physical footprint on macOS (`rusage_info_v2.ri_phys_footprint`) and private
bytes on Windows (`PrivateUsage`): on each system the figure that grows when a
process holds more memory, swapped or compressed included. On Windows
`terminate` ends the process at once, as no signal asks a process without a
console to end. Under `--allow` only an unscoped `proc` permits the four,
since they name no program.

## Consequences

- Runtime in `compiler/rt/native/proc_signal.ail`; lowering in
  `lower_procopt.ail`; test `tests/cases/std_proc_signal.ail`.
- A memory limit as a `RunOptions` field can build on `memory` later.
