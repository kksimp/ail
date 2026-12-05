# 1532. Session tickets and resumption on the TLS server

- **Status:** Accepted
- **Date:** 2026-12-04
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 17 Standard library
- **Spec rules:** [std.net.98](../spec/17-std.md), amends [std.net.47](../spec/17-std.md)

## Context

The TLS server of [ADR 1237](1237-tls-server.md) runs a full handshake on every connection: a certificate chain on
the wire and a signature per handshake (an RSA-2048 signature costs far more than the rest of the handshake). The
client side already resumes ([ADR 1339](1339-tls-session-resumption.md), `std.tls.5`). Browsers, `curl` and load
balancers reconnect often, and the Allium web server's v1 spec (section 3.4) lists session tickets and resumption.

## Decision

1. **Stateless tickets.** The server seals the session's state in the ticket itself, with AES-256-GCM under a
   per-listener key, instead of keeping a session cache. No memory grows with clients, no lock is shared between
   tasks, and any task can resume any session.
2. **`psk_dhe_ke` only.** A resumed handshake still runs X25519, so the ticket key protects the authentication of
   later sessions but never their traffic. `psk_ke` (no key exchange) is refused, which RFC 8446 allows.
3. **What a ticket must match.** The cipher suite, the server name (so a ticket issued for one site's certificate
   never resumes another's under SNI, [ADR 1531](1531-tls-certs-from-text-and-sni.md)), its 7200-second lifetime, and
   a client age no more than 10 s ahead of the server's. Anything else falls back to a full handshake, never an error.
   A bad binder is an error (`decrypt_error`), as the RFC requires.
4. **One ticket per connection**, sent right after the client's Finished, with a constant nonce (the ticket's own
   random nonce keeps them distinct). The client keeps two per origin, so one per connection keeps it supplied.
5. **No resumption after a HelloRetryRequest.** The binder would then cover the retry's transcript; clients that need
   a retry are rare (they guessed the wrong group), and a full handshake is correct.
6. **The key is made at listen time and kept by `set_certs`**, so certificate renewals don't log every client out.
   It is never written anywhere. Sharing one key between processes (a cluster, a zero-downtime restart) needs an
   API to set it, left for when Allium's process handoff is designed.
7. **`c.resumed() bool`** for logs and tests (nginx's `$ssl_session_reused`).

## Rejected alternatives

- **A server-side session cache keyed by session id**: memory per client, a lock on every handshake, and lost on
  restart anyway. TLS 1.3 clients all handle tickets.
- **Rotating the ticket key on a timer**: each process's key already dies with it, and lifetimes are two hours. A
  rotation API can come with the shared-key API.
- **0-RTT early data**: replayable by design; a server must then reason about idempotency per route. Not without a
  designer decision.
- **Several tickets per connection** (as OpenSSL sends two): more bytes on every handshake for little gain with a
  client that reconnects in sequence.

## Consequences

- A resumed handshake sends about 1 KiB less (no certificate chain) and signs nothing.
- The ticket key is the long-term secret of resumption: anyone holding it could impersonate the server to a client
  that resumes, until the tickets expire. It lives only in the process's memory.
- The ticket, seal and binder code is AIL's own and unaudited, like the rest of the TLS stack (`std.net.47`).
