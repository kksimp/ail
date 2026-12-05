# 1502. `io.redirect_stderr`: standard error reopened on a log file

- **Status:** Accepted
- **Date:** 2026-12-04
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); issue #2288; not syntax
- **Topic:** 17 — Standard library
- **Spec rules:** [std.io.9](../spec/17-std.md)

## Context

A long-running server names its error log in its own configuration (nginx `error_log PATH`, Allium's
`error_log`). A program could only write standard error: `std.log` goes to a file only through `LOG_FILE`, which
the program can't set for itself, and a large program's many `io.eprint` calls can't be sent elsewhere without
threading a logger through every package. The native runtime had no `dup2` and no `setenv`.

## Decision

- `io.redirect_stderr(path str, append bool) ! fs.IoError` reopens standard error on `path` (created with mode
  0666 before the umask; appended to, or emptied first).
- Linux and macOS open the file and `dup2` it onto descriptor 2 (`dup3` on Linux ARM64), then close the spare
  descriptor. Descriptor 2 is not close-on-exec, so child processes inherit the log as they inherited the old
  standard error. Windows sets the standard error handle with `SetStdHandle` and closes the handle it replaces,
  unless that handle is also standard output.
- The runtime flushes its output buffer first, so text written before the call reaches the old target.
- A second call is the reopen after a log rotation (`kill -USR1` in nginx). A failed open changes nothing.
- The call is under the `fs` write policy for `path` and has the `io` and `fs` effects.
- Test: `tests/native/run/io_redirect_stderr.ail` (append, reopen, truncate, a failing path).

## Rejected alternatives

- **`env.set(name, value)`** so the program sets `LOG_FILE` for `std.log`. It reaches only `std.log`, not the
  `io.eprint` calls or the runtime's traps, and a process-wide `setenv` is not thread-safe beside other threads
  reading the environment.
- **A general `dup2` in `std.fs`.** Descriptors are a `std.file` detail (ADR 1341) and Windows has none for the
  standard handles; the one need is standard error.
- **Redirecting standard output too.** Not asked for; a server's access log is written as a file already.
