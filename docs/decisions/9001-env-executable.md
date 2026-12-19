# 9001. `env.executable()`: the full path of the running program

- **Status:** Accepted
- **Date:** 2026-12-19
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); not syntax
- **Topic:** 17 — Standard library
- **Spec rules:** [std.env.9](../spec/17-std.md)

The ADR and rule numbers are provisional. The integrator assigns the real ones.

## Context

A program that runs some of its own commands in a child process needs to know which file to start. Lyric Studio's
window runs its engine commands as `studio engine CMD` in a separate process, so a large job can't take the window
down with it. `env.program()` (std.env.4, [ADR 0159](0159-program-arguments.md)) is `argv[0]`, the path as it was
given. A program started through `PATH` gets a bare name, and a relative path stops working after a change of the
working directory, so a program could not reliably start itself. Linux programs worked around it with
`readlink /proc/PID/exe` in a child process. macOS and Windows had no workaround.

## Decision

- `env.executable() str?` in `std.env`, with the `env` effect: the full path of the file the system is running, or
  `none` when the system won't say (Linux without /proc).
- Linux: `readlinkat(AT_FDCWD, "/proc/self/exe")` (aarch64 has no `readlink`). macOS: `proc_pidpath` (libproc),
  the same library `proc.memory` already uses. Windows: `GetModuleFileNameW(NULL)`, narrowed to UTF-8.
- Under `ail run` it is the built program, not the source file: that is the file a child must start.
- Recorded and replayed like `env.program` (replay.nat.1).

## Rejected alternatives

- **Change `env.program()` to the resolved path.** Its rule says "as it was given", and `ail run` relies on
  that to name the source file (std.env.4).
- **Resolve `argv[0]` against `PATH` and the working directory.** That is wrong after a `cd`, and wrong when the
  name on `PATH` changed since the start. The system knows the answer, so the runtime asks it.
- **`_NSGetExecutablePath` on macOS.** It can return a path with `..` or a symbolic link in it. `proc_pidpath`
  gives the resolved path.
