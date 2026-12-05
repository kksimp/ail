# 1536. Client certificates on the TLS server (mutual TLS)

- **Status:** Accepted
- **Date:** 2026-12-04
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 17 Standard library
- **Spec rules:** [std.net.102](../spec/17-std.md)

## Context

Mutual TLS authenticates the client by a certificate: service meshes, internal APIs, admin endpoints and device fleets
use it in place of passwords or tokens. nginx (`ssl_verify_client`), Caddy and Traefik all offer it, and the Allium
web server's v1 spec lists mTLS among the TLS features it needs from `std.net`. The TLS server had no way to ask for
a client certificate.

## Decision

1. **`l.verify_clients(roots, required) ! NetError`** on a TLS listener. `roots` is PEM text, like `TlsCert`
   ([ADR 1531](1531-tls-certs-from-text-and-sni.md)): the program decides where it comes from. `required` false asks
   but lets clients without a certificate in, for sites that authorize per route. Empty `roots` turn it off. The
   setting lives in the listener's certificate set, so it swaps atomically and survives `set_certs`, `set_ocsp` and
   `allow_tls12`.
2. **The same checks as the client's chain verification** (`std.net.5`), with the client-auth extended key usage in
   place of server-auth and no host name: a path to a root, dates, key usage, CA flags, path lengths, name
   constraints. Then the CertificateVerify signature. Failures end the handshake with the alert RFC 8446 names and a
   message that says which check failed.
3. **The program gets the certificate**: `c.client_cert()` (DER, for any field a program needs) and `c.client_name()`
   (the subject's common name, the common case for authorization). Both are empty when no certificate was presented.
4. **No session resumption on such a listener.** A resumed TLS 1.3 handshake carries no certificate
   (RFC 8446 section 4.3.2), so the identity would have to travel in the ticket, and a revoked or expired client
   certificate would keep working until the ticket expired. Every connection presenting its certificate is the
   simple, safe rule; listeners without client certificates keep resuming.
5. **TLS 1.2 too**, with PKCS#1 v1.5 RSA signatures allowed there, since TLS 1.2 clients that predate RFC 8446
   sign with them.

## Rejected alternatives

- **A verification callback** (`fn(cert bytes) bool`): it runs inside the handshake, in the runtime, and invites
  skipping the chain check. Programs that need more than the roots give can still read `c.client_cert()` after the
  handshake and close the connection.
- **Client identity in session tickets**: larger tickets and revocation that lags by the ticket lifetime, for a small
  saving on a minority of listeners.
- **Sending `certificate_authorities`** in the CertificateRequest: clients rarely use it, and it leaks the roots'
  names to anyone who connects.

## Consequences

- AIL servers can authenticate clients by certificate over TLS 1.3 and 1.2.
- AIL's TLS client still answers a certificate request with no certificate; presenting one is a separate change.
- Checked against `openssl s_client -cert` (`tools/native-tls/server-more-check.sh`): ECDSA and RSA client keys,
  another CA's certificate, a server-only certificate, and none.
