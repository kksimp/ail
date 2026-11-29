# 1342. A TLS write lock, and a resend for streams HTTP/2 left unprocessed

- **Status:** Accepted
- **Date:** 2026-11-29
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** standard library; networking; TLS
- **Spec rules:** none (no new behaviour a program can name)
- **Amends:** [ADR 1338](1338-http2-multiplexing.md)
- **Builds on:** [ADR 0836](0836-native-tls.md)

## Context

ADR 1338 left a gap. A server's KeyUpdate that asks for ours is answered by the
task that is reading (`tc_post`): it writes a KeyUpdate record, then switches the
write key and sequence number. A task writing a request at the same moment
could seal a record with the old key after the peer had switched, or with a
sequence number the switch had reset, and the peer then fails with
`bad_record_mac`. The HTTP/2 write lock does not cover the reader.

## Decision

- Each TLS state (client and server) has a write lock word (`TS_WLK`, a futex
  mutex that sleeps in 20 ms slices, as `h2_wlock`). `tc_write_record` holds it
  for the whole call, so records of one call, and of different tasks, reach the
  socket whole and in sealing order.
- The KeyUpdate answer and the write-key switch run under the same lock
  (`tc_write_record_locked`), so no record falls between them.
- Side effect: several tasks may now write on one `Conn` without corrupting its
  records (each write was already one or more whole records).

## Also: a stream the server did not process goes again (issue #1691)

Tasks that start together share one dial (ADR 1338). The dialing task opens
the connection to the others before it has written its own HEADERS, so under
load another task can take stream 1 and the dialing task stream 3. A GOAWAY
that names stream 1 then leaves the dialing task's request unprocessed, but
its request ran on its first connection, where nothing was ever sent again, and
it failed with kind `protocol`. The server's GOAWAY (or REFUSED_STREAM) says
the request was not processed, so it is safe to resend whatever the method:
`http_exchange_on` now takes `again := not fresh`, which `h2_exchange` passes
on, so the first try of any request may be sent again once and the second
never is (no loop). A closed connection with no frame is still sent again
only when the connection was reused (ADR 0915).

Measured with `tests/native/run/net_h2_mux.ail` and six busy loops on four cores:
15 of 25 runs failed before the change (`goaway other err Protocol`), 0 of 40
after. The golden is unchanged.

## Verification

`tools/native-tls/keyupdate-check.sh`: `openssl s_server` sends a KeyUpdate
request every 20 ms while four tasks write 3000 lines on one `connect_tls`
connection. With the lock all lines arrive and the server logs no error; with
the lock made a no-op the server fails with `bad record mac` in 3 runs of 3.
`net_h2_mux` under load is the check for the second part (above).

## Rejected alternatives

- **Do the answer from the writer's next write:** the answer must go out
  promptly, and an idle connection would never send it.
- **One lock for the h2 layer only:** the reader's KeyUpdate answer is in the
  TLS layer, and raw `Conn` users have no h2 lock.
- **Fixing the test's order only (issue #1691):** the race is in the client; any program with two
  tasks and a server that sends GOAWAY could see it.
- **Locking only the key switch:** a record may still be sealed under the old
  key and written after the KeyUpdate record.
