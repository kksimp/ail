# 1339. TLS 1.3 session resumption in the native client

- **Status:** Accepted
- **Date:** 2026-11-28
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** standard library; networking; TLS
- **Spec rules:** `std.tls.5` (new)
- **Builds on:** [ADR 0836](0836-native-tls.md), [ADR 0913](0913-http2-client-over-alpn.md)

## Context

Issue #1331 (item 3): a new connection to a host already visited pays a full
TLS handshake, with the certificate chain verified again. Pages with many
resources (Garlic) open several connections per host. The client ignored
every NewSessionTicket.

## Decision

- The client keeps tickets from NewSessionTicket (RFC 8446 section 4.6.1)
  with the pre-shared key derived from the resumption master secret, in one
  cache (runtime global slot 71) behind a lock: 2 per origin, 16 in all,
  at most the server's lifetime or 7 days.
- The key is host, peer address and whether ALPN was offered, so a ticket is
  not offered across ports or protocol sets.
- A ClientHello offers the newest unexpired ticket with `psk_dhe_ke` only
  (a fresh key share, so forward secrecy is kept) and a binder (section
  4.2.11.2). A ticket is taken out when offered: single use.
- A server that selects it skips Certificate and CertificateVerify; Finished,
  key schedule and ALPN are checked as before. A server that ignores it gets a
  full handshake. The selected suite must have the ticket's hash.
- After a HelloRetryRequest the second hello carries no ticket.
- No 0-RTT early data, ever (replay risk).
- `AIL_NET_DEBUG` prints `tls: HOST resumed handshake` or `full handshake`.

## Verification

`tools/native-tls/resume-check.sh` runs the client against `openssl s_server`
for the three suites (first connection full, the next two resumed), a server
that sends no tickets, and a server restarted between requests (stale ticket,
full handshake again). `tools/native-tls/https-check.sh` still passes.

## Rejected alternatives

- **Resume with a PSK after a HelloRetryRequest** (recompute the binder over
  the restarted transcript): more code in a rare path; dropping the ticket is
  allowed and safe.
- **0-RTT:** replayable requests; the benefit is one round trip.
- **A cache per client value:** the std client has no client value; a global
  cache matches the connection pool.
- **Keying by host only:** servers on other ports have other ticket keys.
