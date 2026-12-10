# 1554. The QUIC TLS client handshake: `net.quic_tls_client`

- **Status:** Accepted
- **Date:** 2026-12-09
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); issue #2397; not syntax
- **Topic:** 17 — Standard library
- **Spec rules:** [std.net.122, std.net.123, std.net.124](../spec/17-std.md)

## Context

Allium proxies to HTTP/3 upstreams with its own QUIC transport and HTTP/3 framing. [ADR 1505](1505-quic-tls-handshake.md)
gave QUIC the server side of the TLS 1.3 handshake with no records (`net.quic_tls`, std.net.105-107); the client
side was missing.

## Decision

- `net.quic_tls_client(host, opts, params) QuicTls ! NetError` returns the same `QuicTls` handle as the server side,
  so a QUIC stack drives both with one type: `take`, `feed`, `secret`, `suite`, `done`, `peer_params`, `alpn`,
  `alert`, `close`. `opts` is `connect_tls_with`'s `TlsOptions` (roots, `verify`, `server_name`, client
  certificate, `alpn`), so the certificate checks are the TCP client's; `alpn` must not be empty (RFC 9001 8.1).
- The ClientHello has no legacy session id, offers TLS 1.3 only and carries quic_transport_parameters (RFC 9001
  8.1-8.4). A HelloRetryRequest for secp256r1 is answered. The server must agree a protocol and send its transport
  parameters. A NewSessionTicket at level 3 is accepted and dropped; no resumption and no early data yet.
- The handshake is a step machine on the TLS client state (`TS_ROLE` 2, QC_* words after the client layout), one
  step per server message, reusing `tc_server_hello`, `tc_alpn`, `tco_roots`, `tco_chain`, `tco_client_cert`, the
  key schedule helpers, and tls_quic.ail's QT_* block for the bytes to send and the secrets. `tc_connect_full` stays
  as it is: it reads records from a socket in one call and cannot wait for bytes the program has not fed yet.
- A failure's `alert()` is the alert the message names (`(decode_error)` gives 50), else 42 for a certificate
  failure and 80 otherwise, for the program's CONNECTION_CLOSE (0x100 plus the alert).
- Runtime: `compiler/rt/native/tls_quic_client.ail`; `qt_of`, `feed`, `done`, `alert` and `close` in tls_quic.ail
  learn the client kind; `tc_server_hello` expects an empty session id echo for QUIC.
- Tests: `tests/native/run/net_quic_tls_client.ail` (against `net.quic_tls` in the same program: secrets, params,
  ALPN, bad name, untrusted roots, verification off, client certificates, refusals) and
  `tools/native-tls/quic-check.sh` against aioquic's server (three suites, server order, HelloRetryRequest to
  P-256, verification off, wrong name, no parameters, no common ALPN).

## Rejected alternatives

- **A separate `QuicTlsClient` type.** The methods and their meaning are the same on both sides; two types would
  double the API and the program's QUIC code for no added safety.
- **Running `tc_connect_full` in a task that waits for fed bytes.** It would reuse more code, but would hide a task
  inside a handle, tie a handshake to the scheduler, and make failures and `close` race with it.
- **Re-running the whole handshake from the start on each `feed`.** Deterministic with a kept random, but it redoes
  the certificate checks and depends on outputs being deduplicated: hard to reason about.
