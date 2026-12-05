# 1534. ACME TLS-ALPN-01 challenge certificates on the TLS server

- **Status:** Accepted
- **Date:** 2026-12-04
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 17 Standard library
- **Spec rules:** [std.net.100](../spec/17-std.md)

## Context

ACME's TLS-ALPN-01 challenge (RFC 8737) proves control of a name over port 443 itself: the certificate authority
connects with ALPN `acme-tls/1` alone and the server name being validated, and expects a self-signed certificate that
carries the critical `acmeIdentifier` extension. It is the only ACME challenge that works when port 80 is closed, and
the one Caddy and Traefik use by default. The Allium web server's ACME client needs the TLS server to answer it on a
live listener, without interrupting normal traffic.

Before this change the certificate parser refused the extension as an unknown critical extension, so the pair could
not even be loaded.

## Decision

1. **The pair says what it is.** A certificate with the `acmeIdentifier` extension (a 32-byte OCTET STRING) is a
   challenge certificate. There is no separate API: the program adds it to the listener's certificates with
   `set_certs` ([ADR 1531](1531-tls-certs-from-text-and-sni.md)) and takes it out the same way.
2. **Only `acme-tls/1` alone reaches it**, as RFC 8737 section 3 requires of the validating client, and only by exact
   name (a wildcard is never validated by TLS-ALPN-01). The handshake agrees `acme-tls/1` even when the listener's
   own protocol list lacks it.
3. **Nothing else sees it.** Ordinary handshakes skip challenge pairs when picking by name and when choosing the
   default pair. A set that holds only challenge pairs still serves its first one, so a listener is never left
   without a certificate.
4. **No resumption** for a challenge handshake: the certificate authority must see the certificate.
5. **The client refuses it.** AIL's TLS client fails a handshake whose leaf is a challenge certificate, since the
   certificate is only meant for the certificate authority.

## Rejected alternatives

- **A separate `l.set_acme_challenge(name, cert, key)` call**: a second place that holds certificates, with its own
  swap and removal rules. The extension already marks the certificate, and `set_certs` already swaps atomically.
- **Serving the challenge pair to any handshake that offers `acme-tls/1` among others**: RFC 8737 says the
  validator offers it alone; accepting a mixed list would let an ordinary client be handed a self-signed
  certificate.
- **Wildcard matching** for challenge pairs: TLS-ALPN-01 cannot validate wildcard names.

## Consequences

- An AIL program can obtain certificates over port 443 alone, with no downtime.
- The challenge path is checked against OpenSSL (`tools/native-tls/server-more-check.sh`) on TLS 1.3 and TLS 1.2.
