# 1506. `Conn.local`: the local address of a connection

- **Status:** Accepted
- **Date:** 2026-12-04
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); issue #2276; not syntax
- **Topic:** 17 — Standard library
- **Spec rules:** [std.net.108](../spec/17-std.md)

## Context

`net.Conn` had `peer()` but no way to read its own end's address. A server bound to `0.0.0.0` or `[::]` must know
which address a client reached: the PROXY protocol header names it, and FastCGI passes it as `SERVER_ADDR`
(nginx `$server_addr`). `Listener.addr` gives only the wildcard.

## Decision

- `c.local() str` returns `getsockname` of the connection's socket, in `peer()`'s text (`ip:port`,
  `[v6]:port`, std.net.86). It is a method on `Conn` with no failure: the socket exists while the handle is
  open, and a closed connection gives `""`, as `peer()` gives what it had.
- Plain and TLS connections are the same socket underneath, so one call serves both. Windows goes through the
  runtime's existing `getsockname` import.
- Recorded and replayed as `peer()` is (`rec_net_local`).
- Test: `tests/native/run/net_conn_local.ail` (accepted and dialled ends, a `0.0.0.0` listener, IPv6 loopback).

## Rejected alternatives

- **Caching the address at accept or connect time**, as `peer` is. It costs a system call on every connection for a
  value most programs never read.
- **A field on `Listener` per accepted connection.** The answer belongs to the connection, and a dialled
  connection has no listener.
- **`local() str ! NetError`.** The only failure is a closed handle, which `peer()` already treats as no error.
