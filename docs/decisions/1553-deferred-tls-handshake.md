# 1553. Deferred server TLS handshakes: TLS after a PROXY protocol header

- **Status:** Accepted
- **Date:** 2026-12-09
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); issue #2392; not syntax
- **Topic:** 17 — Standard library
- **Spec rules:** [std.net.120, std.net.121](../spec/17-std.md)

## Context

A layer-4 load balancer that passes TLS through (AWS NLB, GCP, HAProxy `send-proxy`) tells the server the client's
address with a PROXY protocol header sent in clear text before the client's TLS bytes. A TLS listener ran the
handshake inside `accept`, so the header was read as a ClientHello and the handshake failed. Allium needs nginx's
`listen ... ssl proxy_protocol`. The header's parsing belongs to the program (Allium has it); what was missing is
a handshake the program starts after reading it.

## Decision

- `l.defer_handshake(on) ! NetError` on a TLS listener: `accept` returns the connection before the handshake and
  keeps the listener's certificate set (`TKS_*`, which already carries SNI pairs, ALPN, TLS 1.2, suites, client
  certificates, OCSP, the ticket key and on-demand names) on it.
- `c.handshake(rest bytes) ! NetError` runs the same stepwise server handshake as `accept`. A read of the header
  can take the start of the ClientHello with it, so the handshake reads `rest`, then whatever is still in the
  connection's buffer, then the socket. The bytes are kept on the server state (`TSS_PRE`) and are
  `tc_raw_read`'s first source, so TLS 1.3, TLS 1.2 and the records after the handshake all see them.
  `wait_readable` counts them as readable.
- A failure behaves as one in `accept`: an alert (or the HTTP 400 for plain HTTP), then the connection is closed;
  the error is kind `tls`.
- Runtime: `compiler/rt/native/tls_defer.ail`, with one hook each in `net_accept`, `tc_raw_read` and `nw_held`, and
  two words added to the server state.
- Tests: `tests/native/run/net_tls_deferred.ail` (v1 and v2 headers to `start_tls` clients, refusals, a plain
  client); `tools/native-tls/proxy-check.sh` against Python's `ssl` client with the header and ClientHello in one
  write (non-empty `rest`) and apart, TLS 1.3 and 1.2, and a broken ClientHello.

## Rejected alternatives

- **Parsing PROXY headers in the runtime** (a `proxy_protocol` listener option). It fixes one header format and its
  policy (which sources to trust, v1 or v2, `UNKNOWN`) in std, and Allium already parses both versions for plain
  listeners. The general hook also serves other clear-text preambles.
- **A `handshake()` with no argument that only uses the buffer.** A program that reads the binary v2 header with
  `read_bytes` holds the extra bytes itself and could not give them back.
- **Unread (`c.unread(bytes)`) plus `handshake()`.** Two calls for one step, and an unread on a plain connection
  invites misuse; `rest` keeps the hand-back local to the handshake.

## Later changes

- **2026-12-22, reading ahead.** `tc_raw_read` on a server's connection has a third source, between the bytes handed back
  and the socket: up to 2 KB read ahead (`compiler/rt/native/tls_ahead.ail`). A record used to take one system call for
  its head, one for its body and one that found nothing. Now a small request takes one, and the next read waits first. `tsd_held`
  counts these bytes, so `net.wait_readable` and `net.relay` never wait for a socket whose records are already here.
  Connections of `http.serve` read as before: its readiness set knows the socket only.
