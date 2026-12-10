# 1555. QUIC session tickets and 0-RTT on `net.QuicTls`

- **Status:** Accepted
- **Date:** 2026-12-09
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); issue #2409; not syntax
- **Topic:** 17 — Standard library
- **Spec rules:** [std.net.125, std.net.126, std.net.127](../spec/17-std.md); amends std.net.105
- **Amends:** [ADR 1505](1505-quic-tls-handshake.md) (no tickets, no early data)

## Context

Allium's HTTP/3 needs 0-RTT as an option (off by default): resumption over QUIC, early data on request, the
client's early traffic secret, a way to check remembered transport parameters (RFC 9000 7.4.1), and replay
protection. `net.quic_tls` issued no tickets (the NewSessionTicket the TCP server writes was dropped at the 1-RTT
level) and never accepted early data.

## Decision

- **Tickets.** The server's NewSessionTicket goes out at level 3 (`take(3)`). QUIC tickets are a second ticket
  format: the TCP state (suite, issue time, age mask, PSK, server name), then whether early data is allowed, the
  agreed protocol, and program bytes from `set_ticket_data` (at most 4096). TCP and QUIC tickets never resume each
  other. `resumed()` and `ticket_data()` report the outcome.
- **Early data per handshake.** `allow_early_data(on)` on the server handle, not a listener setting: Allium decides
  per QUIC port and can turn it off without touching the TLS listener. Tickets then carry early_data with
  max_early_data_size 0xffffffff (RFC 9001 4.6.1). Early data is accepted when the ClientHello resumes a ticket that
  allowed it, the protocol is the ticket's (RFC 8446 4.2.10), no HelloRetryRequest came, and the ticket is fresh for
  early data. Then the EncryptedExtensions carry early_data, `early()` is true and `secret(1, false)` is the
  client_early_traffic_secret. QUIC has no EndOfEarlyData (RFC 9001 8.3), so the rest of the handshake is unchanged.
- **Anti-replay: single-use tickets.** The table of tickets used for early data (8 nonce bytes, expiry) hangs off
  the ticket key object, which became a scanned object with a lock word and the table pointer after the AES
  schedule. The ticket key is the scope that opens the tickets, so it is the correct scope (set by the integrator:
  no new runtime global). 65536 slots (1 MiB) made on first use; a full neighbourhood refuses early data, never the
  handshake.
- Runtime: `compiler/rt/native/tls_quic_early.ail`; hooks in tls_quic.ail (`qt_out` level 3, the ClientHello's
  early_data, `qt_ee`) and tls_resume.ail (key object, format 2 in `tsr_issue` and `tsr_accept`).
- Tests: `tests/native/run/net_quic_early_api.ail` (fresh state, the ticket at level 3 with early_data, refusals);
  `tools/native-tls/quic-check.sh` with aioquic's client (resumption, 0-RTT with equal early secrets, replay,
  tickets without early data, early data no longer allowed); `tools/native-tls/resume-check.sh` (TCP) unchanged.

## Rejected alternatives

- **An early-data option on the listener's TLS settings.** It would turn on 0-RTT for every QUIC port of a
  listener at once and mix a QUIC-only behaviour into TCP TLS settings.
- **Exposing the PSK identity and ticket age for the program's own replay window.** Every program would have to
  build the same table, and a mistake there replays requests; single-use in the runtime is the safe default.
- **A process-wide replay table in a runtime global.** No global slot is free, and a per-key table is the right
  scope anyway.
- **Opaque transport-parameter checks in the runtime.** The parameters' meaning is the QUIC stack's; the ticket
  carries the program's bytes and the program compares them.
