# 1505. `net.quic_tls`: the TLS server handshake for QUIC

- **Status:** Accepted
- **Amended by:** [ADR 1555](1555-quic-session-tickets-and-0rtt.md) (session tickets and early data)
- **Date:** 2026-12-04
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); issue #2291; not syntax
- **Topic:** 17 — Standard library
- **Spec rules:** [std.net.105, std.net.106, std.net.107](../spec/17-std.md)
- **Extends:** [ADR 1237](1237-tls-server.md), [ADR 1531](1531-tls-certs-from-text-and-sni.md); ADR 1504 (std.crypto.12-14) gives the packet protection

## Context

QUIC (RFC 9000) runs the TLS 1.3 handshake inside its own packets: handshake messages travel in CRYPTO frames at
three encryption levels, with no TLS records, and QUIC takes the traffic secrets to protect its packets (RFC 9001
section 4). Allium builds QUIC transport, QPACK and HTTP/3 in AIL on `net.udp`, with the packet protection of
std.crypto.12-14. The handshake itself (ClientHello parsing, key schedule, certificates by SNI, CertificateVerify
with ECDSA and RSA-PSS, Finished) is in the runtime's TLS server, and a second copy in AIL would duplicate it and
would need RSA-PSS signing, which `std.crypto` does not have.

## Decision

- `net.quic_tls(l Listener, protocols, params) QuicTls ! NetError`: the handshake answers with the TLS listener's
  certificate set as it is at the call, its `tls_suites` order and its client-certificate setting, so a TLS port and
  its HTTP/3 port serve the same certificates and `set_certs` renewals reach both. QUIC's own ALPN list and the
  program's encoded transport parameters are given at the call.
- A `QuicTls` is a handle like `net.Udp`: `feed(level, data)`, `take(level)`, `secret(level, write)`, `suite()`,
  `done()`, `peer_params()`, `alpn()`, `server_name()`, `alert()`, `close()`. Levels are RFC 9001's numbers
  (0 Initial, 2 Handshake, 3 1-RTT). Values come back through methods rather than a result struct of lists,
  so each step is a plain call and nothing is built that the program doesn't read.
- The runtime runs tls_server.ail's own handshake with no socket. The state carries a QUIC block (`TSS_QUIC`), and
  three hooks in tls_client.ail send it the server's handshake messages (by the level of the current write keys),
  the traffic secrets as the keys are set, and "wait for more" instead of a record read. EncryptedExtensions gets
  the quic_transport_parameters extension. Everything else (suites, HelloRetryRequest, SNI, signatures, Finished)
  is the TCP server's code, unchanged.
- QUIC's own rules (RFC 9001 sections 8.1-8.4) are checked on the ClientHello: TLS 1.3 offered, the transport
  parameters extension present (`missing_extension`), ALPN agreed (`no_application_protocol`), and no legacy
  session id (so no middlebox change_cipher_spec is ever written). TLS 1.2 is off for QUIC whatever the listener
  allows. A failure keeps the TLS alert for the program's CONNECTION_CLOSE (0x100 plus the alert).
- No session tickets and no 0-RTT yet: a ticket would need the early-data rules of RFC 9001 section 4.6, and
  Allium keeps 0-RTT off by default.
- Checked against aioquic 1.9.2's TLS client, CRYPTO bytes only (`tools/native-tls/quic-check.sh`): every suite,
  the server's suite order, a HelloRetryRequest, the client verifying certificate and Finished, the same Handshake
  and 1-RTT secrets on both sides, transport parameters both ways, and the refusals. The TLS-over-TCP checks
  (`server-more-check.sh`, `suites-check.sh`) still pass.

## Rejected alternatives

- **A `std.net.quic_tls` module with `server(certs, alpn, params)`.** A separate certificate list would not see
  `set_certs` renewals of the TLS listener; taking the listener keeps one set.
- **A whole QUIC transport in the runtime.** Loss recovery, flow control, streams and QPACK are policy Allium owns
  and tunes; the runtime gives only what AIL can't write without duplicating the TLS server.
- **A `feed` that returns a struct with lists of `(level, bytes)` and secrets.** Every call would build lists most
  calls leave empty; per-level methods read the same state without allocating.
