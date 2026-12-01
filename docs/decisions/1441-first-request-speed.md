# 1441. Faster first requests: `TCP_NODELAY`, one write for the HTTP/2 preface, side-by-side HTTP/1.1 dials, `net.preconnect`, a set-based `psl`

- **Status:** Accepted
- **Date:** 2026-12-01
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 17 Standard library
- **Spec rules:** [std.net.95](../spec/17-std.md), amends [std.net.94](../spec/17-std.md) (speed only)

## Context

Issues #1971, #1973, #1991 and #1998, found by the Garlic browser against Chromium:

1. **#1971.** No socket had `TCP_NODELAY`, and a new HTTPS connection sent six small writes after the handshake. Nagle's
   algorithm held all but the first until the peer's delayed ACK: the first request of a connection answered about 55 ms
   late.
2. **#1973.** The dial gate (tasks that start together share one HTTP/2 connection) held every later task until the first
   task's handshake ended. On an HTTP/1.1 origin those tasks then dialled one handshake later than they needed to.
3. **#1998.** There was no way to open a pooled connection without a request.
4. **#1991.** `psl.public_suffix` searched three large strings for `"|{rest}|"`: about 2 M instructions a call.

## Decision

1. **Every TCP socket gets `TCP_NODELAY`** (the sockets `net_sys_socket` makes and those `accept` returns; Linux, macOS,
   Windows). The HTTP/2 preface, SETTINGS and the connection WINDOW_UPDATE are written as one TLS record (64 bytes).
2. **An origin that answered ALPN with `http/1.1` is remembered for ten minutes** (sixteen origins, a hash each, in the
   pool object). Requests to it skip the dial gate and dial side by side. After waiting for a gate, a task looks for an
   idle HTTP/1.1 connection before it dials. An origin not yet known behaves as before: the first dial decides whether
   one HTTP/2 connection can serve all.
3. **`net.preconnect(url, opts) ! NetError`** (`std.net.95`) dials as a request does (proxy, TLS, ALPN) and leaves the
   connection idle in the pool: an HTTP/2 connection as the pool keeps them, an HTTP/1.1 one as a kept-alive
   connection. It is a no-op when the origin already has an idle connection. It sends nothing.
4. **`psl` looks labels up in three `Set[str]` built once per process** from the same embedded blobs. The generator
   emits the sets too.

## Rejected alternatives

- **`TCP_CORK` or `MSG_MORE` to coalesce every write.** Linux-only, and it holds data back; `TCP_NODELAY` plus a
  one-record preface does the job on every target.
- **A per-origin connection limit (browsers use six).** A larger change in the pool with its own policy questions;
  not needed to remove the serial dials.
- **Dropping the gate altogether.** Four tasks starting together at an HTTP/2 origin would open four connections.
- **A sorted array and binary search for the suffix list.** A set is simpler and as fast here.
- **`preconnect` returning the `Conn`.** The pool's connections are the HTTP client's; a `Conn` would be a second owner.

## Consequences

- Servers see small segments from the library sooner and more of them; the first byte of a response comes about one
  round trip after the request.
- #1972 (cost of X25519 and ECDSA) is separate.
