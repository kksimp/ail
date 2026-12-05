# 1533. TLS 1.2 on the TLS server, opt-in, ECDHE and AEAD only

- **Status:** Accepted
- **Date:** 2026-12-04
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 17 Standard library
- **Spec rules:** [std.net.99](../spec/17-std.md), amends [std.net.47](../spec/17-std.md)

## Context

The TLS server ([ADR 1237](1237-tls-server.md)) speaks TLS 1.3 only. Public web servers still meet TLS 1.2 clients:
older Android and Java runtimes, embedded HTTP stacks, monitoring agents, corporate middleboxes. The Allium web
server's v1 spec (section 3.4) requires TLS 1.2 with ECDHE and AEAD suites only, the profile Mozilla calls
"intermediate". A server that refuses those clients cannot replace nginx.

## Decision

1. **Opt-in per listener: `l.allow_tls12(on) ! NetError`.** The default stays TLS 1.3 only, so no existing AIL
   server changes what it accepts. The flag lives in the listener's certificate set
   ([ADR 1531](1531-tls-certs-from-text-and-sni.md)) and is kept by `set_certs`.
2. **Only forward-secret AEAD suites.** ECDHE with AES-128-GCM, AES-256-GCM or ChaCha20-Poly1305, over X25519 or
   secp256r1 (both already in the runtime for the client). No static RSA key exchange, no CBC (Lucky13 and padding
   oracles), no SHA-1 signatures, no compression.
3. **RSA signs with PSS when offered, else PKCS#1 v1.5.** TLS 1.2 clients that predate RFC 8446 only know PKCS#1
   v1.5 signatures; that is the population this exists for. The signature is checked with the public key before it
   is sent, as the PSS path does.
4. **Extended master secret when offered** (RFC 7627, the fix for the triple handshake attack), `renegotiation_info`
   answered (RFC 5746), **renegotiation refused** (it ends the connection), and the **downgrade marker** in the server
   random, so a TLS 1.3 client notices an attacker who strips its 1.3 offer.
5. **No TLS 1.2 resumption.** Session ids and RFC 5077 tickets are a second resumption design; the clients that need
   TLS 1.2 are a minority, and a full ECDHE handshake is correct for them.
6. **The record layer** branches on `ts12_on(st)` in `tls_client.ail`'s read, write and close paths: an explicit
   8-byte nonce (the sequence number) for AES-GCM, the RFC 7905 nonce for ChaCha20, and the 13-byte additional data
   of RFC 5246. The handshake lives in its own file, `tls_server12.ail`.
7. **`c.tls_version()`** reports `"1.3"` or `"1.2"`, for logs and for rejecting 1.2 per route.

## Rejected alternatives

- **On by default**: every AIL TLS server would start accepting a weaker protocol without asking. Allium turns it on
  in its own configuration, where the operator decides.
- **A minimum-version option (`min_version: "1.2"`)**: there are only two versions; a boolean says it plainly.
- **CBC suites** for very old clients: the attacks on them are practical, and clients that lack every AEAD suite are
  also too old for SNI-based hosting.
- **TLS 1.2 in the client too**: nothing asked for it; the client keeps speaking TLS 1.3 only.

## Consequences

- AIL servers that call `allow_tls12(true)` serve clients back to roughly 2013.
- The handshake code is AIL's own and unaudited, like the rest of the TLS stack (`std.net.47`).
