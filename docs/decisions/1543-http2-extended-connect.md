# 1543. HTTP/2 extended CONNECT and tunnel streams; `net.wait_readable`

- **Status:** Accepted
- **Date:** 2026-12-07
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); asked for by Allium (WebSocket over HTTP/2); not syntax
- **Topic:** 17 — Standard library
- **Spec rules:** [std.net.117](../spec/17-std.md), [std.net.http2.17-18](../spec/std-net-http2.md)

## Context

Browsers that speak HTTP/2 to a site open its WebSockets on the same connection with extended CONNECT (RFC 8441):
the server announces `SETTINGS_ENABLE_CONNECT_PROTOCOL`, the client sends `:method CONNECT` with `:protocol
websocket` on a stream, and after a `2xx` the stream's DATA carries the WebSocket both ways for as long as it lives.
`std.net.http2` refused `:protocol` as malformed, and `serve_streams` gives streams to the handler one at a time in the
connection's task, so a handler that kept a WebSocket stream open would hold every other stream of the connection.
A proxy has a second connection to carry, the backend's, and a `Conn` is used from one task at a time (std.net.41),
so the connection's task must wait on the client and on every backend at once. [ADR 1509](1509-net-relay.md)
deferred exactly that primitive.

## Decision

- `net.wait_readable(conns List[Conn], ms int) int ! NetError` (std.net.117) gives the index of the first connection
  that has bytes to read (already buffered, decrypted TLS plaintext, or a readable socket) or has reached its end,
  or -1 after `ms` (0 polls once). One `poll` (`WSAPoll` on Windows) over all of them, parking a task as
  `net.relay` does (`compiler/rt/native/net_wait.ail`).
- `http2.ServeOpts { early, extended_connect }` with `serve_streams_with` and `serve_streams_upgraded_with`
  (std.net.http2.17): `extended_connect` announces the setting and accepts a CONNECT with `:protocol`, `:scheme`,
  `:path` and `:authority`; `Stream.protocol` names the protocol. Off by default: a server that cannot carry the
  stream must not invite browsers to use it. The old entry points are unchanged.
- `Stream.tunnel(conn, idle_ms, done)` (std.net.http2.18) hands the stream to `conn` after a `2xx`, and the handler
  returns. From then on the connection's task carries every tunnel whenever it would read from the client: it waits
  on the client and all tunnel connections together, writes the client's DATA to `conn`, sends what `conn` sends as
  DATA within the send windows (a tunnel whose window is shut is not read), ends the stream with END_STREAM when
  `conn` ends, after `idle_ms` with nothing moving, or with RST_STREAM `CANCEL` when a write to `conn` fails. The
  client's END_STREAM half-closes: nothing more goes to `conn`, what it still sends goes to the client. `done(up,
  down)` runs when a tunnel ends, including when the connection ends.
- Tests: `tests/native/run/net_http2_tunnel.ail` (the setting, a tunnel beside an ordinary stream, the backend's
  close, the idle end, `:protocol` refused without the option, `wait_readable`).

## Rejected alternatives

- **A task per stream.** Each handler in its own task, the connection's task talking to them over channels. It
  is the general answer, but it rewrites the session, and the connection's task still could not wait on a channel
  and a socket at once; tunnels are the case that needs concurrency now.
- **A task per tunnel direction.** Shares a `Conn` between tasks, which std.net.41 rules out (TLS state).
- **Polling with a short read timeout.** Wakes idle connections many times a second and adds latency.
- **Extended CONNECT on by default.** Chrome would then open WebSockets over HTTP/2 to servers whose handler
  cannot carry them, where today it falls back to HTTP/1.1.
- **Classic CONNECT (no `:protocol`, a TCP tunnel).** Not asked for; the same `tunnel` would serve it later.
