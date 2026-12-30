# 1508. Unix-domain sockets in `std.net`

- **Status:** Accepted
- **Date:** 2026-12-04
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); issue #2269; not syntax
- **Topic:** 17 — Standard library
- **Spec rules:** [std.net.109, std.net.110](../spec/17-std.md)

## Context

Local application servers (PHP-FPM, uWSGI, gunicorn) listen on Unix-domain sockets by default, and a server behind
another proxy, or an admin API, listens on one so that file permissions limit who may connect. `std.net` had TCP
only, so Allium refused `unix:` backends and listeners.

## Decision

- `net.connect_unix(path)`, `net.connect_unix_within(path, ms)` and `net.listen_unix(path)` return the existing
  `Conn` and `Listener` types. Only the socket's creation and address differ (`AF_UNIX`, `sockaddr_un`;
  `compiler/rt/native/net_unix.ail`); reads, writes, timeouts, `accept`, readiness and `close` are the TCP code,
  so every API that takes a `Conn` works unchanged.
- Addresses read `unix:PATH`: `Listener.addr()`, a dialled connection's `peer()`, and the local end of an accepted
  one. An unnamed client end reads `unix:`. The runtime's address buffers grew from 32 to 112 bytes to hold a
  `sockaddr_un`.
- Paths: not empty, no NUL, at most 107 bytes (103 on macOS); otherwise `bad_url` before any system call.
- A stale socket file (a socket that refuses a connect) is unlinked and the bind retried once, as nginx does at
  startup; a regular file or a live socket is never touched and the call fails with kind `bind`. Windows never
  unlinks. `close` leaves the file: the program removes it, since it may want it kept for a restart.
- Policy: a Unix socket is a file, so both calls are checked as writes to `path` under the `fs` policy and carry
  the `fs` effect besides `net` and `io`.
- Test: `tests/native/run/net_unix.ail` (echo over a socket, addresses, stale-file replacement, a live socket,
  a regular file, a missing path, a long path).

## Rejected alternatives

- **New `UnixConn` and `UnixListener` types.** Every function that takes a `Conn` would need a second form; the
  socket behaves the same once connected.
- **`unix:` addresses in `net.connect` and `net.listen`.** `connect` takes a host and a port, and a path in the host
  argument is ambiguous with a name; a separate call says what it does.
- **Unlinking the file on `close`.** A listener handed to a new process (binary upgrades) must not remove the path
  the new process serves on.
- **`fs.IoError` as the failure type** (the issue's sketch). Every other `std.net` call fails with `NetError`, and
  the kinds (`refused`, `timed_out`, `bind`) are network kinds.
- **Linux abstract names** (a leading NUL). Not portable and not asked for; a NUL in the path is `bad_url`.

## Amendment 2026-12-30: a stale socket file on Windows

`listen_unix` replaces a socket file nobody listens on there too, so a server that ended starts again without
removing the file itself. A socket file is a reparse point with the tag `IO_REPARSE_TAG_AF_UNIX`; anything else is
left alone. Three refused connects over 100 ms count as nobody listening, not one: Winsock may refuse a connect to a
listener whose queue is full. `tests/native/run/net_unix.ail` had not run on Windows before.

Decided by: AI (delegated, ADR 0076).
