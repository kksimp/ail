# 1545. A process that outlives the program, and UDP socket adoption

- **Status:** Accepted
- **Date:** 2026-12-07
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 17 Standard library
- **Spec rules:** [std.proc.17, std.net.117, std.net.118](../spec/17-std.md)

## Context

A server upgrade with no refused connection starts the new binary, hands it the listening sockets, waits until it
serves, then finishes its own requests and exits (nginx's binary upgrade). The Allium web server's v1 spec (section
3.9) requires it (kksimp/ail#2314). [ADR 1537](1537-listen-options.md) gave TCP listeners `l.fd()` and adoption by
`ListenOptions.fd`, but two pieces were missing: every child of `proc.start` is killed when the program ends
(`std.proc.7`) and talks to it over pipes, so the new server died with the old one; and a UDP port (QUIC, DNS) could
not be handed over at all.

## Decision

1. **`proc.start_detached(cmd, args, opts RunOptions) int ! ProcError`** returns the new process's id. It takes the
   `start_with` options (`cwd`, `env`, `clear_env`); `input`, `data` and `timeout_ms` trap, since nothing feeds or
   waits for the process. It returns an `int`, not a `Child`: a `Child` is unique and must be waited or killed, which
   is exactly what a detached process must not be.
2. **The program's own standard streams**, not pipes, and every descriptor that stays open in children (listeners,
   UDP sockets). The new server logs where the old one did.
3. **A session of its own** (`setsid`; `CREATE_NEW_PROCESS_GROUP` on Windows): a terminal's Ctrl+C or hang-up for the
   old server does not reach the new one.
4. **No zombie.** On Linux and macOS a middle process starts the program and exits at once, so the program's parent is
   the system's reaper. The middle process sends the id back on the close-on-exec pipe that also carries a failed
   `execve`'s `errno`; the program's word carries a mark bit, since the two may arrive in either order.
5. **`SIGPIPE` back to its default** in the new program: the runtime ignores it while it feeds children, and an
   ignored signal stays ignored across `execve`.
6. **`net.udp_with(addr, opts ListenOptions) Udp ! NetError` and `u.fd()`** mirror `listen_with` and `l.fd()`: the same
   options struct, `reuse_port` sets `SO_REUSEPORT`, `fd` adopts an inherited IPv4 UDP socket (checked with `SO_TYPE`
   and `getsockname`). `backlog` is checked and unused. Windows fails with kind `other` for both, as `listen_with` does.

## Rejected alternatives

- **A `detached` field on `RunOptions` for `start_with`:** `start_with` returns a `Child`, a unique value that must be
  consumed; a detached `Child` would either be a value with no valid use or weaken `std.proc.7` for every program.
- **A `UdpOptions` struct:** the fields would be `reuse_port` and `fd`, a copy of `ListenOptions`. One struct for both
  socket kinds is one thing to learn.
- **Single fork, child left for the program to reap:** a long-running old server would carry a zombie, and AIL has no
  call to reap a process by id.
- **No new session:** Ctrl+C in a terminal would end the new server together with the old one, which defeats the
  handoff when a server runs in the foreground.

## Consequences

- An upgrade is: `pid := proc.start_detached(env.program(), ["--fds", "{l.fd()},{u.fd()}"], proc.options())?`, the new
  process adopts with `listen_with` and `udp_with`, and the old one drains and exits.
- Windows starts the process detached (inherited standard handles, own process group) but can't adopt sockets yet;
  that needs `WSADuplicateSocket` and is left for when a Windows server asks for it. The Windows path needs a check on
  a Windows machine.
- Test: `tests/native/run/proc_start_detached.ail` (a server hands its TCP listener and UDP socket to a detached child
  and exits; the child answers on both afterwards; plus a missing program and directory, a shared UDP port, and
  adopting a TCP descriptor as UDP).
