# 1503. `l.tls_suites`: a TLS listener's cipher suites, in the server's order

- **Status:** Accepted
- **Date:** 2026-12-04
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); issue #2290; not syntax
- **Topic:** 17 — Standard library
- **Spec rules:** [std.net.104](../spec/17-std.md)
- **Extends:** [ADR 1237](1237-tls-server.md), [ADR 1533](1533-tls12-on-the-server.md)

## Context

A web server's configuration names the cipher suites it accepts and prefers (nginx `ssl_ciphers` with
`ssl_prefer_server_ciphers on`, Caddy `cipher_suites`); Allium's `ciphers` setting needs it. The native TLS server
took the first suite in the client's list that it had, for TLS 1.3 and TLS 1.2 alike, and a listener had no way to
narrow or order them.

## Decision

- `l.tls_suites(names List[str]) ! NetError` beside `allow_tls12`. Handshakes that start afterwards accept only the
  named suites and choose the first listed one the client offers (server order).
- Names: IANA names for all nine suites the server has, and OpenSSL names for the six TLS 1.2 ones (the TLS 1.3
  names are the same in both). An empty list, an unknown or unsupported name (CBC, static RSA) or a duplicate fails
  with `bad_request` at the call, so a configuration typo fails at startup.
- Per version: a version none of whose suites is named keeps all of its suites in the client's order. A list of
  TLS 1.2 suites (as an nginx `ssl_ciphers` line is) leaves TLS 1.3 untouched, as OpenSSL's separate TLS 1.3
  setting does. For TLS 1.2 the pick takes the suites for the key kind of the certificate SNI chose.
- The order lives in the listener's certificate set (TKS_SUITES, nine 4-bit codes in one word, no allocation), so it
  is swapped in atomically like the rest of the set and `set_certs`, `set_ocsp`, `allow_tls12` and
  `verify_clients` carry it over.
- Checked against OpenSSL 3.0 `s_client` (`tools/native-tls/suites-check.sh`, 12 checks): server order over the
  client's for TLS 1.3, TLS 1.2 ECDSA and TLS 1.2 RSA, refusal of a suite left out, TLS 1.3 kept when only TLS 1.2
  suites are named, and the order surviving `set_certs`. `tests/native/run/net_tls_suites.ail` covers the errors.

## Rejected alternatives

- **An OpenSSL cipher string (`"ECDHE+AESGCM:!aNULL"`).** Its grammar (`+`, `!`, `@STRENGTH`, aliases) is a
  language of its own, hard for a reader or an agent to predict; Allium can translate the common forms itself.
- **Client order by default with a separate "prefer server order" switch.** Every configuration that names suites
  expects server order; one call is enough.
- **One list across versions, where a list without TLS 1.3 suites turns TLS 1.3 off.** A TLS 1.3 client that falls
  back to TLS 1.2 sees the downgrade marker and aborts (RFC 8446 4.1.3), so such a listener refuses modern clients;
  the protocol versions are `allow_tls12`'s job.
