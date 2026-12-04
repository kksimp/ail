# 1535. OCSP stapling on the TLS server

- **Status:** Accepted
- **Date:** 2026-12-04
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 17 Standard library
- **Spec rules:** [std.net.101](../spec/17-std.md)

## Context

A browser that wants to know whether a server's certificate was revoked can ask the certificate authority's OCSP
responder, which costs the user a round trip and tells the authority which sites they visit. With stapling the server
fetches a signed OCSP response itself and sends it in the handshake. nginx, Caddy and Traefik all staple, and the
Allium web server's v1 spec lists it among the TLS features it needs from `std.net`.

## Decision

1. **`l.set_ocsp(i, response) ! NetError`**, per pair of the listener's certificates
   ([ADR 1531](1531-tls-certs-from-text-and-sni.md)). Fetching the response is the program's job (Allium's ACME and
   certificate code already talks HTTP to the authority); `std.net` only serves it. Empty bytes stop stapling.
2. **The response is checked before it is served**: a successful basic response whose single response for the
   pair's serial number says `good`, whose `thisUpdate` has come (with five minutes of clock skew) and whose
   `nextUpdate` has not passed. Stapling a revoked or stale response would make strict clients refuse the site, so the
   mistake is reported to the program at once, with the reason. The signature is left to the client, which has the
   issuer's key and is the party that must trust it.
3. **Only clients that ask get it** (`status_request`), as RFC 6066 and RFC 8446 require. TLS 1.3 puts it in the
   leaf's `CertificateEntry`; TLS 1.2 sends a `CertificateStatus` message after the certificate. Both messages are built
   once, when the response is set, so a handshake only picks one.
4. **The swap is atomic**, like `set_certs`: a new set with a copy of the pair replaces the old one, and handshakes
   under way finish with what they started with. `set_certs` brings new pairs with no response, since a response
   belongs to one certificate.

## Rejected alternatives

- **A field on `TlsCert`** (`ocsp bytes`): every program that builds a `TlsCert` would have to pass it, and the
  response changes daily while the certificate changes every few months.
- **Fetching responses inside `std.net`** (as Caddy does): it needs an HTTP client, a schedule and a cache inside the
  TLS server, and a policy for failures; the program can do all of that better in plain code.
- **Verifying the response's signature**: it needs the issuer certificate, which the server's PEM may not include,
  and adds nothing the client doesn't check anyway.
- **`status_request_v2`** (RFC 6961): deprecated, and no current browser sends it.

## Consequences

- AIL servers can staple; clients that require it ("must-staple" certificates) work once the program sets a
  response.
- Checked against `openssl s_client -status` over TLS 1.3 and 1.2 (`tools/native-tls/server-more-check.sh`).
