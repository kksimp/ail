# 1544. `env.set` and `env.unset`: a program changes its own environment

- **Status:** Accepted
- **Date:** 2026-12-07
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); issue #2315; not syntax
- **Topic:** 17 — Standard library
- **Spec rules:** [std.env.7, std.env.8](../spec/17-std.md)

## Context

A server names its error log and level in its own configuration (Allium's `error_log PATH level warn`, changed by a
reload). `std.log` already has levels, a file target, times and rotation (std.log.1-9), but reads them only from
`LOG_LEVEL`, `LOG_FILE`, `LOG_TIME` and the rest, which a program could not set. `io.redirect_stderr`
([ADR 1502](1502-io-redirect-stderr.md)) moves standard error to a file but sets no level. AIL has no global state,
so the other route is a logger passed through every module that reports an error (about 80 call sites in Allium).

## Decision

- `env.set(name str, value str)` and `env.unset(name str)` in `std.env`, with the `env` effect; a run policy must
  cover the name, as for reading it (eff.allow.6).
- No `setenv`. The runtime keeps its own vector of `NAME=VALUE` C strings, first the one the process started with. A
  change builds a copy with the variable replaced, added or left out and publishes it with one compare-and-swap on
  heap word 448 (`H_ENVV`); a writer that loses the race builds again from the newer vector. Readers load the word
  once. Vectors and strings are raw mapped memory outside the collected heap (no write barrier is involved,
  ADR 1541) and are never freed, so a reader on another thread never sees one change or go away. ADR 1502 rejected
  `env.set` because a process-wide `setenv` is not thread-safe beside readers; this design has no such race.
- `env.get`, `env.vars`, the runtime's own variable reads (`SSL_CERT_FILE`, `AIL_HTTP2`, ...) and child processes
  read the current vector. Linux and macOS pass it to `execve`; Windows builds an environment block for
  `CreateProcessW` from it once it differs from the starting one. The auxiliary-vector readers (`vdso_base`, the
  hardware-capability probes) keep reading the starting vector, which the auxiliary vector follows.
- An empty name, a name with `=` or NUL, or a value with NUL traps (`std.env.7`): no environment can hold them, and
  such names come from program text, not input. `env.unset` of a variable that is not set does nothing.
- Each change maps one block (the vector and the new string, a page or more). A configuration reload sets a handful
  of variables, so the memory kept is small; a loop that sets variables millions of times is not the use.
- `std.log` is unchanged: it reads its variables at each message, so `env.set("LOG_LEVEL", "warn")` takes effect at
  the next line.
- Test: `tests/native/run/env_set.ail` (set, replace, empty value, unset, `env.vars`, `std.log` level and file, a
  child process).

## Rejected alternatives

- **`log.configure(level, file)`.** It reaches `std.log` only, not the proxy settings (`HTTPS_PROXY`, `NO_PROXY`) or
  child processes, and still needs process-wide state in the runtime, the same machinery as `env.set` with a
  narrower use. With `env.set` the variables stay the one way to configure `std.log`.
- **libc `setenv` and `unsetenv`.** Not thread-safe beside readers (a reader can see a freed string), and the native
  runtime on Linux has no libc.
- **Freeing old vectors.** Needs a way to know no reader still walks one (hazard pointers or an epoch); not worth it
  for a call made at start-up and on reload.
- **`! fs.IoError` for a bad name or value.** Every call would need `?` for a case that only a bug produces.
