# 1694. On Windows a memory limit covers the child's whole job

- **Status:** Accepted
- **Date:** 2026-12-22
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** standard library: processes (`std.proc`), amends [ADR 1640](1640-proc-memory-limit.md)
- **Spec rules:** [std.proc.22](../spec/17-std.md)

## Context

`sh -c "exec tail /dev/zero"` under a 50 MB `memory_limit` grew to 32 GB on Windows and starved the machine. Windows
has no `exec`: Git's `sh` starts the program as a second process and waits for it. The limit read the memory of the
first process, a small `sh` that only waits, and would also have ended only that one.

`exec` is not needed for that. Git's `bin\sh.exe`, often the first `sh` on `PATH`, is a
[launcher](https://gitforwindows.org/git-wrapper) that starts `usr\bin\sh.exe` and waits for it, so there the limit
missed every script run through `sh`: on ail-win `std_proc_memory_limit` failed with no `exec` in it, and passes with
this decision.

## Decision

With `memory_limit` set, Windows starts the child suspended, puts it in a job object of its own and then lets it run,
so no process it starts can be outside the job. The watch adds up `proc.memory`'s figure over the job's processes, and
past the limit it ends the job. A time limit or `kill` on such a child ends the job as well, or the program being
watched would go on with nothing watching it. When the call returns normally, what still runs in the job goes on, as
before. If the system refuses the job, the child alone is watched. Children with no memory limit start as before.

Linux and macOS keep measuring the child alone: `exec` keeps the process there.

## Rejected alternatives

- **The job's own memory limit** (`JOB_OBJECT_LIMIT_JOB_MEMORY`): allocations past it fail inside the program, which
  then ends with an error of its own, so the caller sees status 1 and not `over_memory`.
- **Finding the children by parent id:** a process started between two looks, or whose parent has ended, is missed.
- **A job for every child:** changes what `kill` and a time limit do for programs that never asked for a limit.
