# 1799. The TLS 1.3 server takes secp256r1 as well as X25519

- **Status:** Accepted
- **Date:** 2026-12-25
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 13 — Standard library
- **Spec rules:** [std.net.47](../spec/17-std.md)
- **Amends:** [ADR 1237](1237-tls-server.md)

## Context

The server exchanged keys over X25519 only, so a client that offers no X25519 (an OpenSSL configured for NIST
curves, for one) got `handshake_failure` over TLS 1.3, though TLS 1.2 with P-256 worked (`std.net.99`). RFC 8446
section 9.1 requires an implementation to support secp256r1 key exchange. The client has offered both since
[ADR 1284](1284-std-db-tls.md).

## Options considered

### Option A — X25519 first, secp256r1 when the client lists no X25519 (chosen)
- **Pros:** clients that have X25519 behave as before; no new setting.
- **Cons:** a client that lists both and sends only a P-256 share pays a HelloRetryRequest, as before.

### Option B — Take whichever share the client sent
- **Pros:** saves that round trip.
- **Cons:** the client's share, not the server's preference, would pick the group.

## Decision

The server picks X25519 when the client lists it and secp256r1 otherwise, and asks for a share of the picked group
with a HelloRetryRequest when none came. The second ClientHello must lead to the same group. A secp256r1 share
must be an uncompressed point on the curve, and the server's scalar goes only through the constant-time
multiplications of `p256_ecdh.ail` and `p256_sign.ail`. A QUIC handshake shares this code.

## Rationale

It meets the RFC's requirement and changes nothing for a client that could already connect.
