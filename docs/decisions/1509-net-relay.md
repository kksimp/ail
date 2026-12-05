# 1509. `net.relay`: a two-way copy between connections for tunnels

- **Status:** Accepted
- **Date:** 2026-12-04
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); issue #2261; not syntax
- **Topic:** 17 — Standard library
- **Spec rules:** [std.net.111](../spec/17-std.md)

## Context

A proxy relays bytes both ways for WebSocket tunnels, `CONNECT` and TCP stream proxying. `std.net` could wait on
only one connection at a time. Allium worked around it with a task per direction on plain TCP, and on TLS (whose
state is not safe to share between a reading and a writing task) with one task polling each side in turn with a
backing-off timeout: up to 50 ms of added latency, wakeups on idle tunnels.

## Decision

- `net.relay(a, b, idle_ms) (int, int) ! NetError` runs the whole tunnel in the calling task:
  `compiler/rt/native/net_relay.ail`. It sends what either connection has already buffered (read buffer, decrypted
  TLS plaintext), then waits on both sockets with one `poll` (`WSAPoll` on Windows) bounded by `idle_ms`, reads
  whichever is ready and writes it to the other side with that side's ordinary (timeout-bounded) write.
- A TLS side is read one record at a time without waiting for a next one, so a post-handshake message (a session
  ticket, a key update) never holds the other direction up. A record that has begun arriving is read to its end,
  bounded by the connection's timeout.
- The relay ends, returning the byte counts, when either side ends its stream (close, close_notify, reset, broken
  pipe; nginx's `stream` default, no half-close) or nothing moves for `idle_ms`. Timeouts on a write and TLS
  failures fail with the failing connection's kind. Neither connection is closed: the caller logs and closes.
- One task owns both connections for the call, which also answers the issue's second question: reading a TLS `Conn`
  in one task while another writes it is not supported, since both touch the session state.
- Tests: `tests/native/run/net_relay.ail` (data sent before the relay, 200 KB lines, the idle end);
  `tools/native-tls/relay-check.sh` (TLS backend `openssl s_server`, which sends session tickets; TLS front with a
  Python `ssl` client and 1 MiB both ways).

## Rejected alternatives

- **`net.wait_readable(conns, ms) int?`.** More general, but the program still copies through its own buffers, must
  remember that buffered TLS plaintext counts as readable, and Allium would rebuild the same loop. It can be added
  later beside `relay`.
- **Making a TLS `Conn` safe for one reader and one writer task.** A lock or split state on every read and write,
  for every program, to serve tunnels.
- **Half-close (forward a FIN and keep the other direction).** Not asked for and not nginx's default; it needs a
  shutdown primitive and a TLS close_notify rule first.
- **A struct result.** A pair reads directly at the call (`up, down := net.relay(...)?`) and adds no type.
