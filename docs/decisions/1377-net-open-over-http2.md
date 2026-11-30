# 1377. `net.open` over HTTP/2

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** standard library; networking
- **Spec rules:** `std.net.90`, `std.net.91`, `std.net.92` (new); `std.net.25`, `std.net.31` (amended)
- **Builds on:** [ADR 0913](0913-http2-client-over-alpn.md), [ADR 1338](1338-http2-multiplexing.md), [ADR 0716](0716-streaming-response-bodies.md); kksimp/ail#1744

## Context

`std.net.31` offered ALPN `h2` unless the body streams, so `net.open` always dialled its own
HTTP/1.1 connection: a streamed response could not share the origin's HTTP/2 connection, and a
program (a browser) had to choose between reading a document as it arrives and multiplexing it
with the page's other requests. Large media and incremental HTML paid an extra TCP and TLS
handshake.

## Decision

- `net.open` offers `h2` like every other call. On `h2` the request is a stream of the origin's
  connection (ADR 1338); `open` returns at the response's HEADERS.
- The body of a streamed stream is a queue of the DATA payloads, linked by the one task that
  reads frames (the producer) and taken by the one task that reads the body (the consumer): no
  lock, no realloc under a reader. `read_bytes` waits for the next frame with the same
  reader-token loop as a whole-response wait, so any task can be the one that reads the socket.
- Flow control: the connection window is credited on arrival (one stalled body must not stall
  the others); the stream window (6 MiB) is credited as the program reads, once a quarter of it
  is consumed. A body nobody reads stalls the server at the window; padding is credited on arrival.
- `close` before the end sends `RST_STREAM(CANCEL)` for the stream and returns its connection
  use; the frames already in flight are credited and dropped.
- A followed redirect cancels the stream instead of reading the body out.
- Errors, timeouts and GOAWAY follow ADR 1338; a streamed body fails the next read, after
  the bytes already received.
- No speed cost on other paths: the DATA handler adds one flag test; `net.request` is unchanged.

## Alternatives rejected

- **Buffer the whole stream, then serve reads.** Defeats incremental parsing and holds up to
  256 MiB.
- **Credit the stream window on arrival.** Unbounded memory for a body nobody reads.
- **A lock around one growable buffer.** The reader reallocs while the consumer copies; a
  collector stop while one task holds the lock and another sleeps on it can deadlock.
- **Keep `net.open` on HTTP/1.1 and add a separate call.** Two ways to do one thing; the
  `Body` type and its rules are the same over both protocols.

## Verification

`tests/interop/h2open/run.sh` runs 14 cases against the Python `h2` library as a real HTTP/2
server over TLS with ALPN: 1 MB and 30 MB bodies (over the window), an empty body, the first piece
read long before a slow body ends, redirect followed and not followed, 204 and 404, a body open while
other requests share the connection, close early (the server sees `RST_STREAM`, the connection serves
the next request), a body nobody reads, a stalled body timing out, and six tasks at once.
