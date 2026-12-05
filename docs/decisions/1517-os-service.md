# 1517. `os.service(name)`: run as a Windows service

- **Status:** Accepted
- **Date:** 2026-12-04
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); issue #2258; not syntax
- **Topic:** 17 — Standard library
- **Spec rules:** [std.os.6, std.os.7](../spec/17-std.md)
- **Extends:** [ADR 1011](1011-os-signals.md) (`os.signals`)

## Context

A server on Windows is expected to run as a service (`sc create`, start at
boot, stop from the Services console). Allium (a web server in AIL) needs it.
The Service Control Manager (SCM) calls back on threads it creates:
`ServiceMain` on a thread of its own and the control handler on the thread
that called `StartServiceCtrlDispatcherW`, and the handler must return a
DWORD. AIL code can't run on a foreign thread (ffi.cb.4), and runtime
functions taken with `fn_addr` don't keep Windows' callee-saved registers.

## Options considered

### Option A — `os.service(name)`; stop arrives as `"TERM"` on `os.signals` (chosen)
- **Pros:** a server's stop path is the same on every OS; one binary runs as a
  service or from a console (the call fails with kind `other` there); no-op on
  Linux and macOS, where systemd and launchd need nothing.
- **Cons:** Windows-only behaviour behind a cross-platform name.

### Option B — a `std.winsvc` module with callbacks the program writes
- **Pros:** full control (pause, custom controls).
- **Cons:** AIL code on SCM threads breaks ffi.cb.4; every server writes the same glue.

### Option C — leave it to a wrapper (NSSM, WinSW)
- **Pros:** no runtime work.
- **Cons:** an extra binary to install; exit codes and stop requests go through a third party.

## Decision

`os.service(name) ! IoError` (std.os.6). On x86-64 Windows the runtime
(`compiler/rt/native/winsvc.ail`) starts a thread that calls
`StartServiceCtrlDispatcherW`; `ServiceMain` is a runtime function that
allocates nothing, registers the handler, reports SERVICE_RUNNING and ends its
thread with `ExitThread` (as the console handler does). The handler is about
160 bytes of x86-64 code written at start that use only volatile registers: STOP
and SHUTDOWN count as the console close event, which `os.signals` already
delivers as `"TERM"` (std.os.4), and report SERVICE_STOP_PENDING; with no
channel watching `"TERM"` it reports SERVICE_STOPPED and ends the process.
`sys_exit` reports SERVICE_STOPPED with the exit status (std.os.7), so a trap
or a non-zero exit shows as a failed service. advapi32 is reached with
`LoadLibraryA`/`GetProcAddress` (the PE writer imports kernel32 only). The
state block hangs off the signal table (global slot 66, word +600), so it
needs no new global slot.

## Rationale

AI understanding: no new concept, a stop is the `"TERM"` a server already
handles. Generated machine code for the handler keeps the compiler's
callback ABI untouched, and it is small enough to check by disassembly.

## Consequences

- ARM64 Windows (experimental) fails with kind `other` until the handler has ARM64 code.
- Pause/continue and custom controls are not accepted.
- Tested on Windows with `sc create`, `sc start`, `sc stop` and a trapping run.

## Rejected alternatives

- **A global slot of its own (75):** a runtime built by a seed from before the
  slot puts the program's first global there, so `sys_exit` read a program
  global as the block and every Windows program built by the seed-built CLI
  crashed (found on ail-win and Evas-PC, 2026-12-05). The signal table is an
  existing slot.
- B: AIL code on SCM threads; boilerplate in every server.
- C: an extra binary and a third party between the SCM and the program.
- A compiler-made callback adapter for runtime functions: changes the callback
  ABI for one caller; the handler needs no AIL values.
