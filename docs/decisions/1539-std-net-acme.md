# 1539. `std.net.acme`: an ACME client for automatic HTTPS

- **Status:** Accepted
- **Renumbered:** 2026-12-05, from 1532, which [ADR 1532](1532-tls-server-session-tickets.md) also took; the integrator gave this one 1539.
- **Date:** 2026-12-04
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 13 — Standard library
- **Spec rules:** [acme.1–14](../spec/std-net-acme.md)
- **Extends:** [ADR 1236](1236-std-crypto-signing.md) (P-256 and ECDSA), [ADR 0418](0418-request-options-and-redirect-rules.md) (`net.request`)

## Context

A server that wants HTTPS without hand-made certificates needs an ACME client
(RFC 8555): Caddy and Traefik get and renew Let's Encrypt certificates on their
own, and Allium, a web server written in AIL, needs the same (its v1 spec puts
the client in std as `std.net.acme`). std had the parts underneath (P-256
ECDSA with RFC 6979 nonces, SHA-256, an HTTPS client, JSON) but nothing that
speaks the protocol, writes a certificate request or reads a certificate's
dates.

## Decision

- A module in AIL, `std/net/acme.ail`, used with `use std.net.acme`.
- A `Client` for one server and one account key: `connect` (reads the
  directory), `register` / `register_eab` / `find_account`, `new_order`,
  `authorization`, `respond`, `wait_authorization`, `finalize`, `download`,
  `revoke`, and `obtain`, which runs a whole issuance through a `Solver`.
- JWS with ES256 and P-256 keys only; `badNonce` retried three times.
- The three challenges: `Pending` carries the HTTP-01 path and body, the
  DNS-01 TXT name and value, and a TLS-ALPN-01 certificate (RFC 8737) the
  module builds.
- The formats the protocol needs, in AIL: a DER writer for PKCS #10 requests,
  SEC 1 keys and the TLS-ALPN-01 certificate; a DER reader for keys (SEC 1,
  PKCS #8) and certificates (dates, subjectAltName, serial, authority key id);
  PEM both ways.
- Renewal facts, not a renewal loop: `renewal_window` (ARI, RFC 9773),
  `cert_id` for an order's `replaces`, and `renew_at` (a third of the lifetime
  left) as the fallback.
- Failures are values: `AcmeError { kind, problem, status, retry_after,
  message }` with an enum `kind` (type.enum.7).
- No syntax or runtime change. Four compiler lines register the module name
  (the loader, the checker's names, two lowering lists), as for `std.net.smtp`.

## Rejected alternatives

- **Storage, locks and a renewal scheduler in std.** They depend on where a
  program keeps state (files, a cluster store) and when it reloads; they go in
  the program (Allium's `acme` module). The client gives the facts a loop needs.
- **A built-in HTTP-01 listener.** The program's own server already owns port
  80; a `Solver` lets it answer from there.
- **RSA keys.** P-256 is accepted by every public ACME CA, signs faster and is
  what `std.crypto` has; RSA can be added as a key type later.
- **A general X.509 / ASN.1 module first.** The client needs a small part of
  DER; a general module is its own design. The reader and writer stay private
  until one exists, then move.
- **Serving TLS-ALPN-01 from the module.** `std.net`'s TLS server refuses a
  certificate with an unknown critical extension and has no per-ALPN
  certificate choice yet; that is TLS server work (SNI and certificate sets,
  in progress). The module makes the certificate; the server change is
  separate.

## Consequences

`tests/cases/std_net_acme.ail` checks keys, thumbprints, a deterministic
request, PEM and certificate reading with no network. `tools/acme-interop/run.sh`
runs the client against Pebble (Let's Encrypt's test server) on loopback: an
account, certificates through HTTP-01, DNS-01 (a wildcard) and TLS-ALPN-01
(served by Python until `std.net` can), renewal information, a renewal naming
the old certificate and a revocation, with Pebble rejecting 10% of nonces. The
code is unaudited and says so.

## Amendment (2026-12-22, recorded after the fact): a local certificate authority (acme.15)

`local_ca` and `local_cert` landed on 2026-12-05 in #2353, for Allium's certificates for internal names. They make a
self-signed root that may sign only end certificates, and server certificates under it for DNS names or IPv4 addresses.
Installing the root in a trust store is the user's step. The pull request records no rejected alternatives.
