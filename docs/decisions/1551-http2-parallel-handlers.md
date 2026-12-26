# 1551. HTTP/2 stream handlers in tasks of their own (`ServeOpts.parallel`)

- **Status:** Accepted
- **Date:** 2026-12-07
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); asked for by Allium (gRPC streams and slow backends over HTTP/2); not syntax
- **Topic:** 17 — Standard library
- **Spec rules:** [std.net.http2.19](../spec/std-net-http2.md)
- **Builds on:** [ADR 1285](1285-std-net-http2-server.md), [ADR 1550](1550-http2-extended-connect.md), [ADR 1342](1342-tls-write-lock.md)

## Context

`serve_streams` runs handlers one at a time in the connection's task. A proxy's handler waits on its backend, so one
slow request, a long upload or a long gRPC stream holds every other stream of the connection, and a browser that
multiplexes a page over one connection waits behind it. The serial model was chosen when a task blocked on a socket
held a pool thread; tasks now park on network I/O (kksimp/ail#2224), so a task per stream is affordable. ADR 1550
rejected a task per stream because the connection's task could not wait on a channel and a socket at once.

## Decision

- `ServeOpts.parallel bool` (default false) and `ServeOpts.idle_ms int` (default 30000), taken by
  `serve_streams_with` and `serve_streams_upgraded_with` (std.net.http2.19). The serial mode is unchanged.
- The connection's task keeps the one `Session` and is the only task that handles frames and writes. A reader task
  reads the connection and hands the bytes over a channel, so the connection's task waits with one `select` on the
  reader and on the handlers' requests. The reader waits with `net.wait_readable` in 1-second slices, because a
  read blocked on a socket ends only at its timeout when another task closes the connection (kksimp/ail#2404);
  that also gives parallel mode its own idle limit, `idle_ms`.
- Each opened stream gets a task that runs the handler in a task of its own, so a trap ends the stream (`500`, or
  RST_STREAM `INTERNAL_ERROR` after `respond`), not the connection. The `Stream` methods send a request to the
  connection's task and wait for its one reply on a channel of the stream's own: `read` waits until body or the end
  arrives, `write` until the send windows let all of `data` out. The connection's task never blocks on a handler.
- Writes take turns frame by frame across streams, as `serve_conn`'s bodies do. Handlers still running count toward
  MAX_CONCURRENT_STREAMS, so resets cannot pile up handlers.
- `tunnel` in parallel mode runs in the handler's task: it carries what the backend sends as `write`s and a second
  task carries the client's DATA to the backend; the same end rules as std.net.http2.18. It returns when the tunnel
  ends, after `done`.
- Reading a `Conn` in one task while another writes relies on ADR 1342: TLS records are sealed whole under the write
  lock, and the reader's KeyUpdate answer takes the same lock. The native HTTP/2 client already uses a connection
  this way (ADR 1338).
- Tests: `tests/native/run/net_http2_parallel.ail` (a stream that waits for a later one, which serial mode would
  never finish; echo with trailers; no response; reset; a trap), `net_http2_parallel_tunnel.ail` (the tunnel run of
  ADR 1550 in parallel mode), `net_http2_parallel_window.ail` (a write that waits for WINDOW_UPDATE).

## Amendment 2026-12-09: open streams, not running handlers, are refused past 100 (kksimp/ail#2419)

Counting running handlers toward MAX_CONCURRENT_STREAMS refused streams the client was allowed to open: RFC 9113
5.1.2 counts a stream as closed once both ends sent END_STREAM, and a client may open a new one as soon as it sees
ours, before the handler's task has told the connection's task it returned. `nghttp -m 1000` got 3 `REFUSED_STREAM`
and `h2load -c 8 -m 100` over TLS 2,913 errors in 8,000 requests. Now `REFUSED_STREAM` follows the open streams
only, as serial mode does (std.net.http2.3), and the connection's task starts at most 100 handlers at once: a stream
opened while 100 run waits in `opened` until one returns. Resets still cannot pile up handlers: a reset stream
leaves `opened` and `streams`, and no more than 100 handler tasks ever run.

Rejected: a higher cap on running handlers (200) with refusal past it: a refusal of a stream the protocol allows
would come back under load, only later.

## Amendment 2026-12-16: `respond` and `finish` do not wait for the connection's task

Each `Stream` call in parallel mode was a request and a reply between the handler's task and the connection's task,
so a short answer (`respond`, `write`, `finish`) cost three round trips, each two task wakes. Now `respond` and
`finish` check what they can in the handler's task (the order of calls, the status, the header and trailer names and
values), encode the header block there, and send it without waiting; the connection's task writes it in its turn,
before anything the handler sends later. A stream the client reset meanwhile fails the handler's next call with
`Closed`, as it would have if the reset had come just after. `read` on a request that ended with its HEADERS (no
body) gives the end at once. Allium's HTTP/2 bench row (h2load, 64 connections x 100 streams, 1 KB file, 2 cloud
cores): server CPU per request about 225 -> 160 µs.

Rejected: a quiet `write` as well: it must wait for the send windows (std.net.http2.19), which only the connection's
task knows. A single "answer" call (headers, body and end in one command): a new API for a gain the quiet calls
mostly give already.

## Amendment 2026-12-19: a small `write` does not wait either

`write` waited for the connection's task to send its bytes, so a short answer still cost one round trip, two task
wakes and a saved stack per request. Now a `write` that leaves no more than 64 KiB of the stream's bytes unsent
(`QUIET_WRITE`, counted in `Link.queued`) is handed over without waiting; past that it waits as before, so a handler
that writes faster than the client reads still waits on the send windows, with at most 64 KiB of its bytes buffered.
The connection's task sends from one write per stream at a time: a write that comes while another of its stream waits
is kept behind it, so the stream's bytes keep their order, and a quiet `finish` or the handler's end waits behind them. A reset stream drops the
bytes; their count stays, so the handler's next writes wait and fail with `Closed`. Allium's HTTP/2 bench row
(1 KB file, 2 cloud cores): server CPU per request 13-33% lower in three alternating runs.

Rejected: an unbounded quiet `write`: a handler streaming a large body to a slow client would buffer all of it.
Asking for the windows first (`window`) and writing quietly within them: two round trips where one did.

## Amendment 2026-12-22: the calls that are ready leave in one write

The connection's task wrote what it had after every call, so a short answer went out in three TLS records and three
system calls (HEADERS, DATA, the empty DATA with END_STREAM), and answers of different streams never shared one. Now it
takes the calls that are already waiting, up to `PAR_BATCH` (128), before it writes, then looks for what the client
sent. It does not wait for a call that has not come, so a handler that responds and then thinks still has its headers
sent at once. Allium's HTTP/2 bench row (1 KB file, 2 cloud cores, medians of five alternating runs): 21,869 -> 27,165
requests/s, server CPU per request 87 -> 71 µs; most answers now take one write.

Rejected: waiting a moment for the rest of an answer: it delays every response that is written in pieces on purpose.

## Amendment 2026-12-22: one task per stream

Each stream had two tasks: one ran the handler, the other only waited for it, to report its end to the connection's
task even after a trap. The waiting one cost a second task record, a saved stack and a wake per request, and thousands
of parked tasks for a worker to look through. A trapped task now runs its `defer`s (own.defer.1, ADR 0047 amendment
2026-12-22), so the handler's own task reports its end in a `defer`. The connection also keeps its write buffer between
writes of up to 16 KiB, and `request_of` builds one map unless a header repeats. Allium's HTTP/2 bench row allocates
8 KB a request instead of 14.

Rejected: tasks kept for the next streams: a handler may wait for long, so a stream must never wait for a free task,
and idle ones would hold their stacks.

## Amendment 2026-12-23: responses share writes, and a whole response is one call

With many requests open, the connection's task ran as soon as one handler had answered, so nearly every response still
left in a write of its own (0.9 `sendto` a request). It now counts the handlers it has spawned that have not begun.
When there are two or more it waits, for at most 1 ms and once per write, until half of them have begun. A lone request
never waits. The number of calls taken before a write (`PAR_BATCH`) is 256.

A short response was four messages to the connection's task (`respond`, `write`, `finish`, the handler's end) and two
maps. `Stream.reply(status, fields, data)` sends it in one, and `ServeOpts.fields_only` leaves out the `headers` and
`query` maps for a handler that reads `fields`. `respond_fields` and `reply` take a list because a `Map` can't hold two
`set-cookie` fields, which every proxy needs to pass on; Allium answered `500` to such a response over HTTP/2.

Allium's HTTP/2 bench row (1 KB file, 2 cloud cores, two alternating runs): about 47,500 requests/s before, 54,000 with
the shared writes, 80,000 with `reply` and `fields_only`; server CPU per request 40, 34 and 24 µs.

Rejected: waiting for every fresh handler (a client with 20 streams open on one connection waited up to 80% longer for
its first answers), and for a fixed count of them (8, 16, 32: less throughput, or the same delay). A `Map[str,
List[str]]` for repeated names: another map per response, and it loses the order. Making `headers` and `query` lazy: a
`pub` field can't be computed on use, so every handler that reads them would change.

## Amendment 2026-12-26: a ready answer needs no task

A server that has the whole response in memory still paid for a task, a channel, a message and two task switches per
request, more than the answer itself. `ServeOpts.at_once` asks a function on the connection's task first: an `Answer`
(`answer_of(status, fields, data)`) goes into the connection's next write, `none` starts the handler. An `Answer` holds
its header block encoded, which any connection can send, because the encoder never uses the dynamic table. The
connection's list of new streams is also walked in place; it was copied for each stream taken.

One 1 KB reply per request over HTTP/2 without TLS (2 cloud cores, 64 connections of 100 streams, medians of five runs in
turn): 282,000 requests/s with a handler task, 972,000 with `at_once`; server CPU per request 6.8 and 2.0 µs.

Rejected: running every handler on the connection's task until it first waits: a task can't be moved off the
connection's stack when it does. A flag on the handler ("never waits"): one handler serves both kinds of request, and
only it can tell them apart. A bare function field, `none` by default: an optional function type can't be written, so
`AtOnce` holds it.

## Rejected alternatives

- **Parallel by default.** Handlers that share state without a `Mutex` would start to race; a server opts in.
- **Handlers write frames themselves under a lock.** Every flow-control and stream-state decision would need the
  session behind a `Mutex`, which copies the whole value on each use (kksimp/ail#2275), and the frame reader would
  still need its own task.
- **Polling the client with a short read timeout in the connection's task.** Adds latency to every request.
- **A blocking read in the reader task.** Closing the connection does not wake it, so a finished connection would
  keep its tasks until the read timeout (30 s by default).
- **Per-stream body queues pushed to handlers.** A handler that stops reading would make the connection's task block
  on its full queue; a request-and-reply per call keeps the connection's task from ever waiting on a handler.
