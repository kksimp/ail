# 1338. HTTP/2 multiplexing in the native `std.net` client

- **Status:** Accepted
- **Date:** 2026-11-28
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** standard library; networking
- **Spec rules:** `std.net.31` (extended)
- **Amended by:** [ADR 1342](1342-tls-write-lock.md) (the KeyUpdate gap below is closed)
- **Builds on:** [ADR 0913](0913-http2-client-over-alpn.md), kksimp/ail#1331, #1636

## Context

The HTTP/2 client (ADR 0913) ran one request per connection at a time: the
connection left the pool while a request used it, so tasks that overlap opened
a connection each, and every https request paid a TLS handshake that HTTP/2
exists to avoid. Net tasks run on real threads, so sharing a connection needs
real locking.

## Decision

- Per-request state moves into a stream object (id, status, headers, body, send
  position, windows, timers); the connection keeps the sockets, the HPACK decoder,
  the connection windows and a table of open streams (at most 128).
- One reader at a time: the task that holds the connection's reader token reads
  frames and routes them by stream id. The others sleep on an event word and
  look at their own stream's done flag (set last, with an atomic store); the
  token passes on when its holder's stream ends. Writes go under a write lock,
  held for one frame, or for a request's HEADERS and CONTINUATION frames
  together with taking its stream id (ids go out in order). A short lock guards
  the stream table and the send windows; nothing blocks under it.
- A connection stays in the pool while streams use it (a use count, up to the
  server's `MAX_CONCURRENT_STREAMS`, 100 until its SETTINGS arrive); an idle one
  is checked when borrowed (expiry, end of file, pending frames handled).
- Tasks that start together at an origin with no connection wait for the first
  to dial (a dial gate per origin in the pool object, lapsing after 30 s).
- A connection failure fails every open stream with the same error. A stream's
  own timeout (`timeout_ms`, `total_ms`) sends RST_STREAM(CANCEL) for that
  stream only. GOAWAY stops new streams and fails those above its last id;
  those and REFUSED_STREAM are sent again once (ADR 0915); a request that got no
  frame before a reused connection closed is sent again as before.

## Consequences

- Overlapping requests to one origin cost one TLS handshake and one socket.
- Known gap (closed by [ADR 1342](1342-tls-write-lock.md)): a server's TLS KeyUpdate that asks for ours is answered by the
  reader without the write lock (`tc_post`), so it could interleave with a
  writer's record; servers rarely send it.
- The write lock is held across a socket write, which can wait for the peer
  (bounded by the connection timeout).

## Rejected alternatives

- A connection per task (the old behaviour): handshakes and sockets for nothing.
- A dedicated reader task per connection: a task blocked on a connection holds a
  pool thread, and a reader would hold one for the connection's life.
- Non-blocking frame assembly under one lock: the TLS record layer reads whole
  records, so it would mean rewriting `tls_client.ail`'s reader.
